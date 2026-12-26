#include "stagekit/stage/water.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

#include "stage/bvh.hpp"

namespace stagekit {
namespace {

constexpr float kStep = 50;
constexpr float kHighestLedge = 37.5F;
constexpr float kRise = 60;
constexpr std::array<Vec3, 4> kSides{{{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}}};
constexpr float kFar = 100000;
constexpr Vec3 kDown{0, -1, 0};

std::optional<float> firstBelow(const Bvh& tree, const Vec3& from) {
    for (const RayHit& hit : tree.along(from, kDown, kFar)) {
        if (hit.triangle->normal().y > kMinFloorNormal) {
            return from.y - hit.distance;
        }
    }
    return std::nullopt;
}

class Basin {
public:
    explicit Basin(const Collision& room) {
        for (const Triangle& triangle : room.triangles) {
            const auto& [a, b, c] = triangle.corners;
            Bvh& tree = room.surfaces.rows.at(triangle.surface).water ? water_ : ground_;
            tree.add(RayTriangle::from(a, c, b));
        }
        water_.build();
        ground_.build();
    }

    [[nodiscard]] std::optional<float> depthAt(const Vec3& point) const {
        const auto top = firstBelow(water_, point);
        const auto bottom = firstBelow(ground_, point);
        if (!top || !bottom || *bottom >= *top) {
            return std::nullopt;
        }
        return *top - *bottom;
    }

    [[nodiscard]] bool hasWayOut(const Vec3& point, float top) const {
        return std::ranges::any_of(kSides, [&](const Vec3& side) {
            const Vec3 edge = point + side * kStep;
            return isAbove(edge, top) && isAbove(edge + side * kStep + Vec3{0, kRise, 0}, top);
        });
    }

private:
    [[nodiscard]] bool isAbove(const Vec3& point, float top) const {
        const auto ground = firstBelow(ground_, point);
        return ground && *ground >= top;
    }

    Bvh water_, ground_;
};

}  // namespace

WaterDepth measureWater(const Collision& room, const Bounds& area) {
    const Basin basin(room);
    const float top = area.high.y;
    const float eye = top + kHighestLedge;
    WaterDepth out;
    for (float x = area.low.x + kStep / 2; x < area.high.x; x += kStep) {
        for (float z = area.low.z + kStep / 2; z < area.high.z; z += kStep) {
            const auto depth = basin.depthAt({x, eye, z});
            if (!depth) {
                continue;
            }
            out.deepest = std::max(out.deepest, *depth);
            out.hasWayOut = out.hasWayOut || basin.hasWayOut({x, eye, z}, top);
        }
    }
    return out;
}

}  // namespace stagekit
