#include "stagekit/stage/nature.hpp"

#include <algorithm>
#include <cmath>

namespace stagekit::nature {
namespace {

constexpr int kCurveSteps = 16;
constexpr int kTries = 12;

float gridValue(int x, int y, std::uint32_t seed) {
    std::uint32_t value = static_cast<std::uint32_t>(x) * 374761393U +
                          static_cast<std::uint32_t>(y) * 668265263U + seed * 2246822519U;
    value = (value ^ value >> 13U) * 1274126177U;
    value ^= value >> 16U;
    return static_cast<float>(value >> 8U) / 0x1p23F - 1.0F;
}

Vec3 spline(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, float t) {
    const float t2 = t * t;
    const float t3 = t2 * t;
    return (b * 2.0F + (c - a) * t + (a * 2.0F - b * 5.0F + c * 4.0F - d) * t2 +
            (b * 3.0F - a - c * 3.0F + d) * t3) *
           0.5F;
}

}  // namespace

float smoothstep(float low, float high, float value) {
    const float t = std::clamp((value - low) / (high - low), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

float mix(float a, float b, float amount) { return a + (b - a) * amount; }

float noise(float x, float y, std::uint32_t seed) {
    const float left = std::floor(x);
    const float top = std::floor(y);
    const int column = static_cast<int>(left);
    const int row = static_cast<int>(top);
    const float u = smoothstep(0, 1, x - left);
    const float v = smoothstep(0, 1, y - top);
    return mix(mix(gridValue(column, row, seed), gridValue(column + 1, row, seed), u),
               mix(gridValue(column, row + 1, seed), gridValue(column + 1, row + 1, seed), u), v);
}

float fractalNoise(float x, float y, int octaves, std::uint32_t seed) {
    float total = 0;
    float weight = 0;
    float size = 1;
    for (int octave = 0; octave < octaves; ++octave) {
        total += noise(x / size, y / size, seed + static_cast<std::uint32_t>(octave)) * size;
        weight += size;
        size /= 2;
    }
    return total / weight;
}

Curve::Curve(std::span<const Vec3> points, bool closed) : closed_(closed) {
    if (points.size() < 2) {
        fail("a curve needs at least two points");
    }
    const int count = static_cast<int>(points.size());
    const auto point = [&](int index) {
        const int wrapped = closed ? (index + count) % count : std::clamp(index, 0, count - 1);
        return points[static_cast<std::size_t>(wrapped)];
    };
    const int spans = closed ? count : count - 1;
    for (int span = 0; span < spans; ++span) {
        for (int step = 0; step < kCurveSteps; ++step) {
            points_.push_back(spline(point(span - 1), point(span), point(span + 1), point(span + 2),
                                     static_cast<float>(step) / kCurveSteps));
        }
    }
    points_.push_back(point(spans));
    lengths_.push_back(0);
    for (std::size_t index = 1; index < points_.size(); ++index) {
        const Vec3 step = points_[index] - points_[index - 1];
        lengths_.push_back(lengths_.back() + std::hypot(step.x, step.z));
    }
}

Vec3 Curve::at(float along) const {
    const float distance = std::clamp(along, 0.0F, length());
    const auto after = std::upper_bound(lengths_.begin() + 1, lengths_.end() - 1, distance);
    const auto index = static_cast<std::size_t>(after - lengths_.begin());
    const float span = std::max(lengths_[index] - lengths_[index - 1], 1e-6F);
    return points_[index - 1] +
           (points_[index] - points_[index - 1]) * ((distance - lengths_[index - 1]) / span);
}

Vec3 Curve::direction(float along) const {
    constexpr float kReach = 40;
    float ahead = along + kReach;
    float behind = along - kReach;
    if (closed_ && (along < kReach || along > length() - kReach)) {
        ahead = std::fmod(ahead, length());
        behind = std::fmod(behind + length(), length());
    }
    Vec3 out = at(ahead) - at(behind);
    out.y = 0;
    return normalized(out);
}

CurvePoint Curve::nearest(float x, float z) const {
    CurvePoint best;
    float closest = std::numeric_limits<float>::infinity();
    for (std::size_t index = 0; index + 1 < points_.size(); ++index) {
        const Vec3& a = points_[index];
        const Vec3 step = points_[index + 1] - a;
        const float size = std::max(step.x * step.x + step.z * step.z, 1e-6F);
        const float t = std::clamp(((x - a.x) * step.x + (z - a.z) * step.z) / size, 0.0F, 1.0F);
        const Vec3 point = a + step * t;
        const float distance = std::hypot(x - point.x, z - point.z);
        if (distance < closest) {
            closest = distance;
            best = {distance, mix(lengths_[index], lengths_[index + 1], t), point,
                    normalized({step.x, 0, step.z})};
        }
    }
    return best;
}

bool Curve::contains(float x, float z) const {
    bool inside = false;
    for (std::size_t index = 0; index + 1 < points_.size(); ++index) {
        const Vec3& a = points_[index];
        const Vec3& b = points_[index + 1];
        if ((a.z > z) != (b.z > z) && x < a.x + (b.x - a.x) * (z - a.z) / (b.z - a.z)) {
            inside = !inside;
        }
    }
    return inside;
}

std::vector<Spot> scatter(const shapes::Area& area, float spacing, const Density& density,
                          std::uint32_t seed) {
    if (!(spacing > 0) || area.maxX <= area.minX || area.maxZ <= area.minZ) {
        fail("planting needs a positive spacing and area");
    }
    Random random(seed);
    std::vector<Spot> out;
    const float width = area.maxX - area.minX;
    const float depth = area.maxZ - area.minZ;
    const auto tries = static_cast<std::size_t>(width * depth / (spacing * spacing) * kTries);
    for (std::size_t attempt = 0; attempt < tries; ++attempt) {
        Spot spot{area.minX + width * random.unit(), area.minZ + depth * random.unit(),
                  360 * random.unit(), random.unit()};
        const float roll = random.unit();
        const float chance = density(spot.x, spot.z);
        const float gap = spacing / std::sqrt(std::max(chance, 0.05F));
        const auto isClose = [&](const Spot& other) {
            return std::hypot(other.x - spot.x, other.z - spot.z) < gap;
        };
        if (roll < chance && std::ranges::none_of(out, isClose)) {
            out.push_back(spot);
        }
    }
    return out;
}

}  // namespace stagekit::nature
