#include "stage/room_raycaster.hpp"

#include <algorithm>
#include <cmath>
#include <map>

#include "stagekit/formats/image.hpp"
#include "stagekit/formats/material_fields.hpp"

namespace stagekit {
namespace {

constexpr float kSwimDepth = 80;
constexpr float kFar = 100000;
constexpr float kReach = 220;
constexpr float kSight = 1500;
constexpr float kMatchDistance = 45;
constexpr float kSteep = 0.6F;
constexpr float kSamePlace = 3;
constexpr float kMaxHoles = 0.05F;
constexpr std::array<float, 3> kBodyHeights{75, 105, 135};

Opacity opacityOf(const Model& model, const Material& material) {
    if (material.byte(field::kBlend, 0) != 0) {
        return Opacity::Translucent;
    }
    for (const auto& slot : material.textures) {
        if (!slot) {
            continue;
        }
        const Image image = Image::decode(model.textures.at(*slot));
        const auto holes = std::ranges::count_if(
            image.pixels, [](const Color& color) { return color[3] < kAlphaCutoff; });
        if (static_cast<float>(holes) > kMaxHoles * static_cast<float>(image.pixels.size())) {
            return Opacity::Cutout;
        }
    }
    return Opacity::Opaque;
}

std::optional<RayHit> facing(const std::vector<RayHit>& hits, const Vec3& ray) {
    for (const RayHit& hit : hits) {
        if (dot(hit.triangle->normal(), ray) < 0) {
            return hit;
        }
    }
    return std::nullopt;
}

void add(Bvh& tree, const Vec3& a, const Vec3& b, const Vec3& c, std::size_t tag) {
    tree.add({a, b - a, c - a, 1, tag});
}

}  // namespace

float RayHits::distanceOf(const std::optional<RayHit>& hit) {
    return hit ? hit->distance : kReach + kMatchDistance;
}

bool RayHits::hasInvisibleWall() const {
    return wall && wall->distance < kReach && distanceOf(drawn) > wall->distance + kMatchDistance &&
           wall->triangle->normal().y < kSteep;
}

bool RayHits::lacksCollision() const {
    return opaque && opaque->distance < kReach &&
           distanceOf(wall) > opaque->distance + kMatchDistance &&
           std::abs(opaque->triangle->normal().y) < kSteep;
}

RoomRaycaster::RoomRaycaster(const Room& room) {
    const Collision& collision = room.collision();
    for (const Triangle& triangle : collision.triangles) {
        const bool water = collision.surfaces.rows.at(triangle.surface).water;
        const auto& [a, b, c] = triangle.corners;
        add(water ? water_ : solid_, a, c, b, 0);
    }
    for (const ModelBatch& batch : room.models()) {
        addDrawn(batch.model());
    }
    solid_.build();
    water_.build();
    drawn_.build();
}

void RoomRaycaster::addDrawn(const Model& model) {
    std::map<std::size_t, Opacity> opacities;
    for (const Mesh& mesh : model.meshes) {
        const Material& material = model.materials.at(mesh.material);
        if (!opacities.contains(mesh.material)) {
            opacities[mesh.material] = opacityOf(model, material);
        }
        const Opacity opacity = opacities[mesh.material];
        if (opacity == Opacity::Translucent) {
            continue;
        }
        const std::size_t tag = styles_.size();
        styles_.push_back(
            {material.name, opacity, material.byte(field::kCullMode, 3) != field::kCullBack});
        for (std::size_t at = 0; at + 2 < mesh.vertices.size(); at += 3) {
            add(drawn_, mesh.vertices[at].position, mesh.vertices[at + 1].position,
                mesh.vertices[at + 2].position, tag);
        }
    }
}

std::optional<Floor> RoomRaycaster::floorAt(const Vec3& point, float from) const {
    const Vec3 down{0, -1, 0};
    const auto below = facing(solid_.along({point.x, from, point.z}, down, kFar), down);
    if (!below) {
        return std::nullopt;
    }
    Floor floor{from - below->distance, below->triangle->normal().y > kSteep};
    for (const RayHit& hit : water_.along({point.x, kFar, point.z}, down, 2 * kFar)) {
        const float height = kFar - hit.distance - kSwimDepth;
        if (height > floor.height && height < from + kSwimDepth) {
            floor = {height, true};
        }
    }
    return floor;
}

bool RoomRaycaster::isBlocked(const Vec3& feet, const Vec3& direction, float distance) const {
    return std::ranges::any_of(kBodyHeights, [&](float height) {
        return facing(solid_.along(feet + Vec3{0, height, 0}, direction, distance), direction)
            .has_value();
    });
}

RayHits RoomRaycaster::cast(const Vec3& eye, const Vec3& ray) const {
    RayHits out;
    out.wall = facing(solid_.along(eye, ray, kReach + kMatchDistance), ray);
    for (const RayHit& hit : drawn_.along(eye, ray, kReach + kMatchDistance)) {
        if (!isVisible(hit, ray)) {
            continue;
        }
        if (!out.drawn) {
            out.drawn = hit;
        }
        if (styleOf(hit).opacity == Opacity::Opaque) {
            out.opaque = hit;
            break;
        }
    }
    return out;
}

std::optional<RayHit> RoomRaycaster::backfaceAt(const Vec3& eye, const Vec3& ray) const {
    std::optional<RayHit> nearest;
    for (const RayHit& hit : drawn_.along(eye, ray, kSight)) {
        if (styleOf(hit).opacity != Opacity::Opaque) {
            continue;
        }
        if (nearest && hit.distance >= nearest->distance + kSamePlace) {
            break;
        }
        if (isVisible(hit, ray)) {
            return std::nullopt;
        }
        if (!nearest) {
            nearest = hit;
        }
    }
    return nearest;
}

const std::string& RoomRaycaster::materialOf(const RayHit& hit) const {
    return styleOf(hit).material;
}

const RoomRaycaster::DrawStyle& RoomRaycaster::styleOf(const RayHit& hit) const {
    return styles_[hit.triangle->tag];
}

bool RoomRaycaster::isVisible(const RayHit& hit, const Vec3& ray) const {
    return styleOf(hit).doubleSided || dot(hit.triangle->normal(), ray) < 0;
}

}  // namespace stagekit
