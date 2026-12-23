#include "stage/bvh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace stagekit {
namespace {

constexpr std::size_t kLeafSize = 6;
constexpr float kMargin = 0.125F;

float component(const Vec3& v, int axis) {
    if (axis == 0) {
        return v.x;
    }
    return axis == 1 ? v.y : v.z;
}

bool intersects(const Bounds& box, const Vec3& from, const Vec3& inverse, float reach) {
    float near = 0;
    float far = reach;
    for (int axis = 0; axis < 3; ++axis) {
        const float a =
            (component(box.low, axis) - component(from, axis)) * component(inverse, axis);
        const float b =
            (component(box.high, axis) - component(from, axis)) * component(inverse, axis);
        near = std::max(near, std::min(a, b));
        far = std::min(far, std::max(a, b));
    }
    return near <= far;
}

std::optional<float> distanceTo(const RayTriangle& triangle, const Vec3& from, const Vec3& ray,
                                float reach) {
    const Vec3 p = cross(ray, triangle.edge2);
    const float size = dot(triangle.edge1, p);
    if (std::abs(size) < 1e-6F) {
        return std::nullopt;
    }
    const Vec3 offset = from - triangle.corner;
    const float u = dot(offset, p) / size;
    const Vec3 q = cross(offset, triangle.edge1);
    const float v = dot(ray, q) / size;
    const float along = dot(triangle.edge2, q) / size;
    if (u >= 0 && v >= 0 && u + v <= 1 && along > 0 && along < reach) {
        return along;
    }
    return std::nullopt;
}

}  // namespace

void Bvh::add(const RayTriangle& triangle) {
    triangles_.push_back(triangle);
    nodes_.clear();
}

void Bvh::build() {
    if (nodes_.empty() && !triangles_.empty()) {
        split(0, triangles_.size());
    }
}

std::size_t Bvh::split(std::size_t first, std::size_t count) {
    const std::size_t self = nodes_.size();
    nodes_.push_back({});
    Bounds bounds;
    Bounds centers;
    for (std::size_t index = first; index < first + count; ++index) {
        const RayTriangle& triangle = triangles_[index];
        bounds.add(triangle.corner);
        bounds.add(triangle.corner + triangle.edge1);
        bounds.add(triangle.corner + triangle.edge2);
        centers.add(triangle.center());
    }
    const Vec3 margin{kMargin, kMargin, kMargin};
    nodes_[self].bounds = {bounds.low - margin, bounds.high + margin};
    if (count <= kLeafSize) {
        nodes_[self].first = first;
        nodes_[self].count = count;
        return self;
    }
    const Vec3 size = centers.size();
    int axis = size.y > size.x ? 1 : 0;
    if (size.z > component(size, axis)) {
        axis = 2;
    }
    const auto begin = triangles_.begin() + static_cast<std::ptrdiff_t>(first);
    std::nth_element(begin, begin + static_cast<std::ptrdiff_t>(count / 2),
                     begin + static_cast<std::ptrdiff_t>(count),
                     [&](const RayTriangle& a, const RayTriangle& b) {
                         return component(a.center(), axis) < component(b.center(), axis);
                     });
    split(first, count / 2);
    const std::size_t right = split(first + count / 2, count - count / 2);
    nodes_[self].right = right;
    return self;
}

template <typename Visit>
void Bvh::visit(const Vec3& from, const Vec3& ray, float reach, const Visit& onHit) const {
    const Vec3 inverse{1 / ray.x, 1 / ray.y, 1 / ray.z};
    std::array<std::size_t, 64> stack{};
    std::size_t count = nodes_.empty() ? 0 : 1;
    while (count > 0) {
        const std::size_t at = stack[--count];
        const Node& node = nodes_[at];
        if (!intersects(node.bounds, from, inverse, reach)) {
            continue;
        }
        for (std::size_t index = node.first; index < node.first + node.count; ++index) {
            const auto distance = distanceTo(triangles_[index], from, ray, reach);
            if (distance && !onHit(triangles_[index], *distance)) {
                return;
            }
        }
        if (node.count == 0) {
            stack[count++] = node.right;
            stack[count++] = at + 1;
        }
    }
}

float Bvh::visibility(const Vec3& from, const Vec3& ray, float reach) const {
    float light = 1;
    visit(from, ray, reach, [&](const RayTriangle& triangle, float) {
        light *= 1 - triangle.opacity;
        return light >= 0.01F;
    });
    return light < 0.01F ? 0 : light;
}

std::vector<RayHit> Bvh::along(const Vec3& from, const Vec3& ray, float reach) const {
    std::vector<RayHit> out;
    visit(from, ray, reach, [&](const RayTriangle& triangle, float distance) {
        out.push_back({distance, &triangle});
        return true;
    });
    std::ranges::sort(out, {}, &RayHit::distance);
    return out;
}

}  // namespace stagekit
