#include "stagekit/stage/hidden_faces.hpp"

#include <algorithm>

#include "stage/bvh.hpp"

namespace stagekit {
namespace {

constexpr float kReach = 60;
constexpr float kTowardCorner = 0.7F;

Bvh treeOf(const std::vector<const Model*>& models) {
    Bvh out;
    for (const Model* model : models) {
        for (const Mesh& mesh : model->meshes) {
            for (std::size_t at = 0; at + 2 < mesh.vertices.size(); at += 3) {
                out.add(RayTriangle::from(mesh.vertices[at].position,
                                          mesh.vertices[at + 1].position,
                                          mesh.vertices[at + 2].position));
            }
        }
    }
    out.build();
    return out;
}

bool isBarrier(const Surface& surface) {
    return surface.passes(PassFlag::Camera) && !surface.passes(PassFlag::Link);
}

bool isHidden(const Triangle& triangle, const Surface& surface, const Bvh& drawn) {
    const Vec3 center = triangle.center();
    const Vec3 normal = triangle.normal();
    const auto bare = [&](const Vec3& corner) {
        const Vec3 point = center + (corner - center) * kTowardCorner;
        return drawn.visibility(point - normal * kReach, normal, 2 * kReach) == 1;
    };
    const auto bareCorners = std::ranges::count_if(triangle.corners, bare);
    return isBarrier(surface) ? bareCorners > 1 : bareCorners == 3 && bare(center);
}

}  // namespace

std::vector<bool> findHiddenFaces(const Collision& collision,
                                  const std::vector<const Model*>& drawn) {
    const Bvh tree = treeOf(drawn);
    std::vector<bool> out;
    out.reserve(collision.triangles.size());
    for (const Triangle& triangle : collision.triangles) {
        out.push_back(isHidden(triangle, collision.surfaces.rows.at(triangle.surface), tree));
    }
    return out;
}

}  // namespace stagekit
