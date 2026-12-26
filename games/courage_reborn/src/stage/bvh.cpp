#include "stage/bvh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <utility>

namespace stagekit {
namespace {

constexpr std::size_t kLeafSize = 6;
constexpr float kMargin = 0.125F;
constexpr std::size_t kBins = 16;
constexpr std::size_t kMostUneven = 16;
constexpr std::size_t kDeepest = 192;
constexpr float kMissed = std::numeric_limits<float>::infinity();

float component(const Vec3& v, int axis) {
    if (axis == 0) {
        return v.x;
    }
    return axis == 1 ? v.y : v.z;
}

float entryOf(const Bounds& box, const Vec3& from, const Vec3& inverse, float reach) {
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
    return near <= far ? near : kMissed;
}

bool intersects(const Bounds& box, const Vec3& from, const Vec3& inverse, float reach) {
    return entryOf(box, from, inverse, reach) < kMissed;
}

std::optional<SurfaceHit> hitOn(const RayTriangle& triangle, const Vec3& from, const Vec3& ray,
                                float reach) {
    const Vec3 p = cross(ray, triangle.edge2);
    const float size = dot(triangle.edge1, p);
    if (std::abs(size) < 1e-6F) {
        return std::nullopt;
    }
    const Vec3 offset = from - triangle.corner;
    const float u = dot(offset, p) / size;
    if (u < 0 || u > 1) {
        return std::nullopt;
    }
    const Vec3 q = cross(offset, triangle.edge1);
    const float v = dot(ray, q) / size;
    const float along = dot(triangle.edge2, q) / size;
    if (v >= 0 && u + v <= 1 && along > 0 && along < reach) {
        return SurfaceHit{along, u, v, &triangle};
    }
    return std::nullopt;
}

void include(Bounds& bounds, const RayTriangle& triangle) {
    bounds.add(triangle.corner);
    bounds.add(triangle.corner + triangle.edge1);
    bounds.add(triangle.corner + triangle.edge2);
}

struct Bin {
    Bounds bounds;
    std::size_t count = 0;

    void add(const Bin& other) {
        bounds.merge(other.bounds);
        count += other.count;
    }

    [[nodiscard]] float cost() const {
        const Vec3 size = bounds.size();
        return static_cast<float>(count) * (size.x * size.y + size.y * size.z + size.z * size.x);
    }
};

template <typename BinOf>
std::size_t cheapestBorder(std::span<const RayTriangle> triangles, const BinOf& binOf) {
    std::array<Bin, kBins> bins;
    for (const RayTriangle& triangle : triangles) {
        Bin& bin = bins[binOf(triangle)];
        include(bin.bounds, triangle);
        ++bin.count;
    }
    std::array<float, kBins> costs{};
    Bin left;
    Bin right;
    for (std::size_t border = 1; border < kBins; ++border) {
        left.add(bins[border - 1]);
        costs[border] += left.cost();
        right.add(bins[kBins - border]);
        costs[kBins - border] += right.cost();
    }
    return static_cast<std::size_t>(std::min_element(costs.begin() + 1, costs.end()) -
                                    costs.begin());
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

std::size_t Bvh::partition(std::size_t first, std::size_t count, const Bounds& centers) {
    const Vec3 size = centers.size();
    int axis = size.y > size.x ? 1 : 0;
    if (size.z > component(size, axis)) {
        axis = 2;
    }
    const std::span<RayTriangle> part = std::span(triangles_).subspan(first, count);
    const float low = component(centers.low, axis);
    const float scale = kBins / std::max(component(size, axis), kMargin);
    const auto binOf = [&](const RayTriangle& triangle) {
        const float at = (component(triangle.center(), axis) - low) * scale;
        return std::min(static_cast<std::size_t>(std::max(at, 0.0F)), kBins - 1);
    };
    const std::size_t border = cheapestBorder(part, binOf);
    const auto rest = std::ranges::partition(
        part, [&](const RayTriangle& triangle) { return binOf(triangle) < border; });
    const std::size_t left = count - rest.size();
    return std::min(left, rest.size()) < count / kMostUneven + 1 ? count / 2 : left;
}

std::size_t Bvh::split(std::size_t first, std::size_t count) {
    const std::size_t self = nodes_.size();
    nodes_.push_back({});
    Bounds bounds;
    Bounds centers;
    for (std::size_t index = first; index < first + count; ++index) {
        const RayTriangle& triangle = triangles_[index];
        include(bounds, triangle);
        centers.add(triangle.center());
    }
    const Vec3 margin{kMargin, kMargin, kMargin};
    nodes_[self].bounds = {bounds.low - margin, bounds.high + margin};
    if (count <= kLeafSize) {
        nodes_[self].first = first;
        nodes_[self].count = count;
        return self;
    }
    const std::size_t middle = first + partition(first, count, centers);
    split(first, middle - first);
    const std::size_t right = split(middle, first + count - middle);
    nodes_[self].right = right;
    return self;
}

template <typename Visit>
void Bvh::visit(const Vec3& from, const Vec3& ray, float reach, const Visit& onHit) const {
    const Vec3 inverse{1 / ray.x, 1 / ray.y, 1 / ray.z};
    std::array<std::size_t, kDeepest> stack;
    stack[0] = 0;
    std::size_t count = nodes_.empty() ? 0 : 1;
    while (count > 0) {
        const std::size_t at = stack[--count];
        const Node& node = nodes_[at];
        if (!intersects(node.bounds, from, inverse, reach)) {
            continue;
        }
        for (std::size_t index = node.first; index < node.first + node.count; ++index) {
            const auto hit = hitOn(triangles_[index], from, ray, reach);
            if (hit && !onHit(triangles_[index], hit->distance)) {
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

std::optional<SurfaceHit> Bvh::nearest(const Vec3& from, const Vec3& ray, float reach) const {
    struct Step {
        std::size_t node;
        float entry;
    };
    const Vec3 inverse{1 / ray.x, 1 / ray.y, 1 / ray.z};
    const auto stepTo = [&](std::size_t node) {
        return Step{node, entryOf(nodes_[node].bounds, from, inverse, reach)};
    };
    std::array<Step, kDeepest> stack;
    stack[0] = {0, 0};
    std::size_t count = nodes_.empty() ? 0 : 1;
    std::optional<SurfaceHit> out;
    while (count > 0) {
        const auto [at, entry] = stack[--count];
        if (entry >= reach) {
            continue;
        }
        const Node& node = nodes_[at];
        for (std::size_t index = node.first; index < node.first + node.count; ++index) {
            if (const auto hit = hitOn(triangles_[index], from, ray, reach)) {
                out = hit;
                reach = hit->distance;
            }
        }
        if (node.count == 0) {
            Step near = stepTo(at + 1);
            Step far = stepTo(node.right);
            if (far.entry < near.entry) {
                std::swap(near, far);
            }
            for (const Step& step : {far, near}) {
                if (step.entry < reach) {
                    stack[count++] = step;
                }
            }
        }
    }
    return out;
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
