#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "stage/bvh.hpp"
#include "stagekit/stage/lamp.hpp"

namespace stagekit {

struct LightPatch {
    std::array<Vec3, 3> corners;
    std::array<Vec3, 3> normals;
    Vec3 color;
};

inline constexpr float kMostBuried = 0.3F;

struct Gathered {
    Vec3 light;
    float buried = 0;
};

class LightTracer {
public:
    LightTracer(std::vector<LightPatch> patches, std::vector<Lamp> lamps, const Vec3& shade);

    void settle(int bounces, int rays);
    [[nodiscard]] Vec3 direct(const Vec3& point, const Vec3& normal, std::uint32_t seed,
                              int rays) const;
    [[nodiscard]] Gathered bounced(const Vec3& point, const Vec3& normal, std::uint32_t seed,
                                   int rays) const;
    [[nodiscard]] Vec3 around(const Vec3& point, std::uint32_t seed, int rays) const;
    [[nodiscard]] float lampsSeen(const Vec3& point, std::uint32_t seed, int rays) const;

private:
    struct Spot {
        Vec3 point;
        Vec3 normal;
    };

    struct Incoming {
        Vec3 light;
        bool isBuried = false;
    };

    void addSpots();
    [[nodiscard]] Incoming along(const Vec3& from, const Vec3& ray) const;
    [[nodiscard]] float visible(const Lamp& lamp, const Vec3& from, std::uint32_t seed,
                                int rays) const;

    std::vector<LightPatch> patches_;
    std::vector<Lamp> lamps_;
    Vec3 shade_;
    Bvh tree_;
    std::vector<Spot> spots_;
    std::vector<std::array<std::size_t, 3>> spotsOf_;
    std::vector<Vec3> lit_;
};

[[nodiscard]] Vec3 toVec(const Rgb& color);

}  // namespace stagekit
