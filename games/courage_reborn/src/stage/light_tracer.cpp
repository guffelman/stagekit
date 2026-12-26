#include "stage/light_tracer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numbers>
#include <utility>

#include "stage/sky_rays.hpp"
#include "stagekit/utility/parallel.hpp"

namespace stagekit {
namespace {

constexpr float kFarthest = 100000;
constexpr float kOpenAt = 700;
constexpr float kFadeSteepness = 9;
constexpr float kNearest = 0.18F;
constexpr float kLongerReach = 1.7F;
constexpr float kLampGain = 1.1F;
constexpr float kFaintest = 0.002F;
constexpr float kSoftSide = 0.1F;
constexpr float kConeEdge = 0.15F;
constexpr float kPlainLampSize = 12;
constexpr float kFlameSize = 20;
constexpr float kFlameTall = 34;
constexpr float kSpread = 2.4F;
constexpr float kMostSpread = 0.8F;
constexpr int kSpotRays = 4;
constexpr float kSpotSize = 40;
constexpr float kSpotTurns = 1.5F;

constexpr float kTurn = 2 * std::numbers::pi_v<float>;

struct Shares {
    float a;
    float b;
};

float unit(std::uint32_t value) { return static_cast<float>(value >> 8U) / 16777216.0F; }

std::uint32_t mixed(std::uint32_t value) {
    value = (value ^ value >> 16U) * 0x7FEB352DU;
    value = (value ^ value >> 15U) * 0x846CA68BU;
    return value ^ value >> 16U;
}

class Scatter {
public:
    explicit Scatter(std::uint32_t seed) : first_(unit(mixed(seed))), second_(unit(mixed(~seed))) {}

    [[nodiscard]] Shares at(int index) const {
        const auto step = static_cast<float>(index);
        const float a = first_ + step * 0.7548777F;
        const float b = second_ + step * 0.5698403F;
        return {a - std::floor(a), b - std::floor(b)};
    }

private:
    float first_;
    float second_;
};

struct Frame {
    Vec3 aside;
    Vec3 up;
    Vec3 ahead;

    explicit Frame(const Vec3& normal)
        : aside(normalized(std::abs(normal.y) < 0.9F ? cross(normal, {0, 1, 0})
                                                     : cross(normal, {1, 0, 0}))),
          up(normal),
          ahead(cross(aside, normal)) {}

    [[nodiscard]] Vec3 turned(const Vec3& ray) const {
        return aside * ray.x + up * ray.y + ahead * ray.z;
    }
};

Vec3 towardSurface(const Shares& shares) {
    const float radius = std::sqrt(shares.a);
    return {radius * std::cos(kTurn * shares.b), std::sqrt(1 - shares.a),
            radius * std::sin(kTurn * shares.b)};
}

Vec3 anywhere(const Shares& shares) {
    const float height = 1 - 2 * shares.a;
    const float radius = std::sqrt(std::max(0.0F, 1 - height * height));
    return {radius * std::cos(kTurn * shares.b), height, radius * std::sin(kTurn * shares.b)};
}

Vec3 times(const Vec3& a, const Vec3& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }

Vec3 spreadBy(const Vec3& color) {
    const float most = std::max({color.x, color.y, color.z, kFaintest});
    return color * std::min(kSpread, kMostSpread / most);
}

float fade(float share) {
    const float rest = 1 - share * share;
    return rest * rest / (1 + kFadeSteepness * share * share);
}

float cone(const Lamp& lamp, const Vec3& ray) {
    if (lamp.cone == 0) {
        return 1;
    }
    const float edge = std::cos(lamp.cone * std::numbers::pi_v<float> / 180);
    return std::clamp((-dot(lamp.direction, ray) - edge) / kConeEdge, 0.0F, 1.0F);
}

Vec3 sizeOf(const Lamp& lamp) {
    if (lamp.flame == 0) {
        return {kPlainLampSize, kPlainLampSize, kPlainLampSize};
    }
    const float wide = kFlameSize * lamp.flame;
    return {wide, kFlameTall * lamp.flame * lamp.flameHeight, wide};
}

float strength(const Lamp& lamp, const Vec3& point) {
    const Vec3 away = lamp.position - point;
    const float distance = length(away);
    const float reach = lamp.reach * kLongerReach;
    if (distance >= reach) {
        return 0;
    }
    return kLampGain * fade(std::max(distance / reach, kNearest)) *
           cone(lamp, away * (1 / std::max(distance, 1.0F)));
}

std::array<int, 6> cellOf(const Vec3& point, const Vec3& normal) {
    const auto rounded = [](float value) { return static_cast<int>(std::lround(value)); };
    return {rounded(point.x / kSpotSize),   rounded(point.y / kSpotSize),
            rounded(point.z / kSpotSize),   rounded(normal.x * kSpotTurns),
            rounded(normal.y * kSpotTurns), rounded(normal.z * kSpotTurns)};
}

}  // namespace

Vec3 toVec(const Rgb& color) {
    return Vec3{static_cast<float>(color[0]), static_cast<float>(color[1]),
                static_cast<float>(color[2])} *
           (1.0F / 255);
}

LightTracer::LightTracer(std::vector<LightPatch> patches, std::vector<Lamp> lamps,
                         const Vec3& shade)
    : patches_(std::move(patches)), lamps_(std::move(lamps)), shade_(shade) {
    for (LightPatch& patch : patches_) {
        patch.color = spreadBy(patch.color);
    }
    for (std::size_t index = 0; index < patches_.size(); ++index) {
        const auto& [a, b, c] = patches_[index].corners;
        RayTriangle triangle = RayTriangle::from(a, b, c);
        triangle.tag = index;
        tree_.add(triangle);
    }
    tree_.build();
    addSpots();
}

void LightTracer::addSpots() {
    std::map<std::array<int, 6>, std::size_t> known;
    for (const LightPatch& patch : patches_) {
        const Vec3 middle = (patch.corners[0] + patch.corners[1] + patch.corners[2]) * (1.0F / 3);
        std::array<std::size_t, 3>& spots = spotsOf_.emplace_back();
        for (std::size_t corner = 0; corner < spots.size(); ++corner) {
            const Vec3& p = patch.corners[corner];
            const Vec3& n = patch.normals[corner];
            const auto [found, added] = known.try_emplace(cellOf(p, n), spots_.size());
            if (added) {
                spots_.push_back({p + (middle - p) * 0.1F, n});
            }
            spots[corner] = found->second;
        }
    }
}

void LightTracer::settle(int bounces, int rays) {
    std::vector<Vec3> first(spots_.size());
    forEachInParallel(spots_.size(), [&](std::size_t index) {
        const auto& [point, normal] = spots_[index];
        first[index] = direct(point, normal, static_cast<std::uint32_t>(index), kSpotRays);
    });
    lit_ = first;
    for (int bounce = 0; bounce < bounces; ++bounce) {
        std::vector<Vec3> next(spots_.size());
        forEachInParallel(spots_.size(), [&](std::size_t index) {
            const auto& [point, normal] = spots_[index];
            next[index] = first[index] +
                          bounced(point, normal, static_cast<std::uint32_t>(index), rays).light;
        });
        lit_ = std::move(next);
    }
}

float LightTracer::visible(const Lamp& lamp, const Vec3& from, std::uint32_t seed, int rays) const {
    const Scatter scatter(seed);
    const Vec3 size = sizeOf(lamp);
    float total = 0;
    for (int index = 0; index < rays; ++index) {
        const Vec3 goal = lamp.position + times(anywhere(scatter.at(index)), size);
        total += tree_.visibility(from, goal - from, 1);
    }
    return total / static_cast<float>(rays);
}

Vec3 LightTracer::direct(const Vec3& point, const Vec3& normal, std::uint32_t seed,
                         int rays) const {
    const Vec3 from = point + normal * kRayOffset;
    Vec3 out;
    for (const Lamp& lamp : lamps_) {
        const Vec3 ray = normalized(lamp.position - point);
        const float facing = std::max(0.0F, (dot(normal, ray) + kSoftSide) / (1 + kSoftSide));
        const float share = facing * strength(lamp, point);
        if (share > kFaintest) {
            out = out + toVec(lamp.color) * (share * visible(lamp, from, seed, rays));
        }
    }
    return out;
}

LightTracer::Incoming LightTracer::along(const Vec3& from, const Vec3& ray) const {
    const auto hit = tree_.nearest(from, ray, kFarthest);
    if (!hit) {
        return {shade_};
    }
    const Vec3 fill = shade_ * std::min(1.0F, hit->distance / kOpenAt);
    const std::size_t patch = hit->triangle->tag;
    if (dot(hit->triangle->normal(), ray) > 0) {
        return {fill, true};
    }
    const auto& [a, b, c] = spotsOf_[patch];
    const Vec3 light = lit_[a] * (1 - hit->u - hit->v) + lit_[b] * hit->u + lit_[c] * hit->v;
    return {fill + times(light, patches_[patch].color)};
}

Gathered LightTracer::bounced(const Vec3& point, const Vec3& normal, std::uint32_t seed,
                              int rays) const {
    const Vec3 from = point + normal * kRayOffset;
    const Frame frame(normal);
    const Scatter scatter(seed);
    Gathered out;
    int counted = 0;
    for (int index = 0; index < rays; ++index) {
        const Incoming found = along(from, frame.turned(towardSurface(scatter.at(index))));
        if (found.isBuried) {
            continue;
        }
        out.light = out.light + found.light;
        ++counted;
    }
    out.buried = 1 - static_cast<float>(counted) / static_cast<float>(rays);
    out.light = out.light *
                (1 / static_cast<float>(out.buried > kMostBuried ? rays : std::max(counted, 1)));
    return out;
}

Vec3 LightTracer::around(const Vec3& point, std::uint32_t seed, int rays) const {
    const Scatter scatter(seed);
    Vec3 out;
    for (int index = 0; index < rays; ++index) {
        out = out + along(point, anywhere(scatter.at(index))).light;
    }
    return out * (1 / static_cast<float>(rays));
}

float LightTracer::lampsSeen(const Vec3& point, std::uint32_t seed, int rays) const {
    float full = 0;
    float seen = 0;
    for (const Lamp& lamp : lamps_) {
        const float share = strength(lamp, point);
        if (share > kFaintest) {
            full += share;
            seen += share * visible(lamp, point, seed, rays);
        }
    }
    return full > 0 ? seen / full : 1;
}

}  // namespace stagekit
