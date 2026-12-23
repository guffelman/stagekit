#pragma once

#include <cstdint>
#include <functional>
#include <random>
#include <span>
#include <vector>

#include "stagekit/stage/shapes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit::nature {

class Random {
public:
    explicit Random(std::uint32_t seed) : source_(seed) {}

    [[nodiscard]] float unit() { return static_cast<float>(source_() >> 8U) / 0x1p24F; }
    [[nodiscard]] float between(float low, float high) { return low + (high - low) * unit(); }
    [[nodiscard]] std::size_t below(std::size_t count) { return source_() % count; }

private:
    std::mt19937 source_;
};

[[nodiscard]] float smoothstep(float low, float high, float value);
[[nodiscard]] float mix(float a, float b, float amount);
[[nodiscard]] float noise(float x, float y, std::uint32_t seed = 0);
[[nodiscard]] float fractalNoise(float x, float y, int octaves, std::uint32_t seed = 0);

struct CurvePoint {
    float distance = 0;
    float along = 0;
    Vec3 point;
    Vec3 direction;
};

class Curve {
public:
    explicit Curve(std::span<const Vec3> points, bool closed = false);

    [[nodiscard]] float length() const { return lengths_.back(); }
    [[nodiscard]] Vec3 at(float along) const;
    [[nodiscard]] Vec3 direction(float along) const;
    [[nodiscard]] CurvePoint nearest(float x, float z) const;
    [[nodiscard]] bool contains(float x, float z) const;

private:
    std::vector<Vec3> points_;
    std::vector<float> lengths_;
    bool closed_;
};

struct Spot {
    float x = 0;
    float z = 0;
    float yaw = 0;
    float random = 0;
};

using Density = std::function<float(float x, float z)>;

[[nodiscard]] std::vector<Spot> scatter(const shapes::Area& area, float spacing,
                                        const Density& density, std::uint32_t seed);

}  // namespace stagekit::nature
