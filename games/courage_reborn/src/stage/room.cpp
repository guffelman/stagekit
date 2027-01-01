#include <algorithm>
#include <cmath>

#include "courage/stage/baked_light.hpp"
#include "courage/stage/flames.hpp"
#include "courage/stage/shapes.hpp"
#include "courage/stage/stage.hpp"
#include "stagekit/formats/picture_moves.hpp"

namespace stagekit {
namespace {

constexpr float kPadLift = 4;
constexpr float kPadCell = 50;
constexpr float kPadReach = 150;
constexpr float kMaxDistance = 1'000'000;

void checkReach(unsigned room, const Vec3& point) {
    for (const float value : {point.x, point.y, point.z}) {
        if (!(std::abs(value) <= kMaxDistance)) {
            fail("room {} has a corner at {} {} {}, the limit is {} units", room, point.x, point.y,
                 point.z, kMaxDistance);
        }
    }
}

std::vector<Triangle> padOver(const Collision& ground, const Vec3& center, float halfX,
                              float halfZ) {
    const int columns = std::max(1, static_cast<int>(std::ceil(2 * halfX / kPadCell)));
    const int rows = std::max(1, static_cast<int>(std::ceil(2 * halfZ / kPadCell)));
    std::vector<Vec3> points;
    for (int row = 0; row <= rows; ++row) {
        for (int column = 0; column <= columns; ++column) {
            const float x =
                center.x +
                halfX * (2 * static_cast<float>(column) / static_cast<float>(columns) - 1);
            const float z =
                center.z + halfZ * (2 * static_cast<float>(row) / static_cast<float>(rows) - 1);
            const auto floor = ground.ground({x, center.y + kPadReach, z});
            points.push_back({x, (floor ? floor->height : center.y) + kPadLift, z});
        }
    }
    std::vector<Triangle> out;
    const auto at = [&](int column, int row) {
        return points[static_cast<std::size_t>(row * (columns + 1) + column)];
    };
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const Vec3 a = at(column, row);
            const Vec3 b = at(column, row + 1);
            const Vec3 c = at(column + 1, row + 1);
            const Vec3 d = at(column + 1, row);
            out.push_back({{a, b, c}});
            out.push_back({{a, c, d}});
        }
    }
    return out;
}

}  // namespace

std::string clockFile(std::size_t slot) {
    const std::string model = modelFile(static_cast<unsigned>(slot % kModelSlots));
    return model.substr(0, model.find('.')) + ".btk";
}

void Room::addModelAt(const Model& model, const Matrix& matrix, unsigned slot) {
    if (slot >= kModelSlots) {
        fail("model slot must be 0 to {}, not {}", kModelSlots - 1, slot);
    }
    for (const Mesh& mesh : model.meshes) {
        for (const Vertex& vertex : mesh.vertices) {
            checkReach(id_, matrix.point(vertex.position));
        }
    }
    if (longestEdge_ == 0) {
        models_[slotFor(model, slot)].add(model, matrix);
        return;
    }
    const Model fine = divided(model, matrix, longestEdge_);
    models_[slotFor(fine, slot)].add(fine, matrix);
}

std::size_t Room::slotFor(const Model& model, unsigned wanted) {
    if (models_[wanted].fits(model)) {
        return wanted;
    }
    for (std::size_t slot = models_.size() - 1; slot > 0; --slot) {
        if (models_[slot].fits(model)) {
            return slot;
        }
    }
    models_.emplace_back();
    if (!models_.back().fits(model)) {
        fail("a model in room {} has more corners than the game can draw at once", id_);
    }
    return models_.size() - 1;
}

bool Room::canBurn(std::size_t slot, const Model& flames) const {
    if (slot % kModelSlots == 0) {
        return false;
    }
    if (slot < kModelSlots && animations_.contains(clockFile(slot))) {
        return false;
    }
    return slot >= models_.size() ||
           (models_[slot].fits(flames) && !hasMoves(models_[slot].model()));
}

Room Room::withFlames() const {
    Room out = *this;
    const Model flames = flameModel(lamps_);
    if (flames.meshes.empty()) {
        return out;
    }
    std::size_t slot = 1;
    while (!canBurn(slot, flames)) {
        ++slot;
    }
    out.models_.resize(std::max(models_.size(), slot + 1));
    out.models_[slot].add(flames, {});
    out.flameSlot_ = slot;
    if (slot < kModelSlots) {
        out.addAnimation(clockFile(slot), flameAnimation());
    }
    return out;
}

std::vector<Room> Room::twins(unsigned firstId) const {
    std::vector<Room> out;
    for (std::size_t at = kModelSlots; at < models_.size(); ++at) {
        const std::size_t slot = at % kModelSlots;
        if (slot == 0) {
            out.push_back(Room(firstId + static_cast<unsigned>(out.size()), id_));
        }
        out.back().models_[slot] = models_[at];
        if (at == flameSlot_) {
            out.back().addAnimation(clockFile(slot), flameAnimation());
        }
    }
    return out;
}

void Room::addCollisionAt(const Collision& collision, const Matrix& matrix) {
    for (const Triangle& triangle : collision.triangles) {
        for (const Vec3& corner : triangle.corners) {
            checkReach(id_, matrix.point(corner));
        }
    }
    collision_.append(collision, matrix);
}

void Room::addCollision(const Model& model, const Placement& placement, const Surface& surface) {
    addCollision(shapes::toCollision(model, surface), placement);
}

void Room::place(const Model& model, const Placement& placement, const Surface& surface) {
    addModel(model, placement);
    addCollision(model, placement, surface);
}

void Room::addAssets(const RoomAssets& assets) {
    for (const auto& [name, model] : assets.models) {
        addModelAt(model, Matrix{}, modelSlot(name));
    }
    animations_.insert(assets.animations.begin(), assets.animations.end());
    Collision solid = assets.collision;
    for (Surface& row : solid.surfaces.rows) {
        row = row.withoutLinks();
    }
    addCollision(solid);
}

void Room::addAnimation(const std::string& name, const Bytes& animation) {
    animations_.insert_or_assign(name, animation);
}

void Room::addExitPad(const Vec3& center, float halfX, float halfZ, unsigned exit) {
    const std::vector<Triangle> pad = padOver(collision_, center, halfX, halfZ);
    const std::uint16_t surface = collision_.addSurface(Surface{}.withExit(exit));
    for (const Triangle& triangle : pad) {
        collision_.triangles.push_back({triangle.corners, surface});
    }
}

std::optional<float> Room::groundHeight(float x, float z, float from) const {
    const auto hit = collision_.ground({x, from, z});
    if (!hit) {
        return std::nullopt;
    }
    return hit->height;
}

}  // namespace stagekit
