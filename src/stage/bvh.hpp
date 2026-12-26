#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "stagekit/utility/math.hpp"

namespace stagekit {

struct RayTriangle {
    Vec3 corner;
    Vec3 edge1;
    Vec3 edge2;
    float opacity = 1;
    std::size_t tag = 0;

    [[nodiscard]] static RayTriangle from(const Vec3& a, const Vec3& b, const Vec3& c) {
        return {a, b - a, c - a};
    }

    [[nodiscard]] Vec3 center() const { return corner + (edge1 + edge2) * (1.0F / 3); }
    [[nodiscard]] Vec3 normal() const { return normalized(cross(edge2, edge1)); }
};

struct RayHit {
    float distance;
    const RayTriangle* triangle;
};

struct SurfaceHit {
    float distance;
    float u;
    float v;
    const RayTriangle* triangle;
};

class Bvh {
public:
    void add(const RayTriangle& triangle);
    void build();
    [[nodiscard]] float visibility(const Vec3& from, const Vec3& ray, float reach) const;
    [[nodiscard]] std::optional<SurfaceHit> nearest(const Vec3& from, const Vec3& ray,
                                                    float reach) const;
    [[nodiscard]] std::vector<RayHit> along(const Vec3& from, const Vec3& ray, float reach) const;

private:
    struct Node {
        Bounds bounds;
        std::size_t first = 0;
        std::size_t count = 0;
        std::size_t right = 0;
    };

    std::size_t partition(std::size_t first, std::size_t count, const Bounds& centers);
    std::size_t split(std::size_t first, std::size_t count);
    template <typename Visit>
    void visit(const Vec3& from, const Vec3& ray, float reach, const Visit& onHit) const;

    std::vector<RayTriangle> triangles_;
    std::vector<Node> nodes_;
};

}  // namespace stagekit
