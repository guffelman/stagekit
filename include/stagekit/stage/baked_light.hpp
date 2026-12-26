#pragma once

#include <array>
#include <string_view>

#include "stagekit/stage/daylight.hpp"
#include "stagekit/stage/room.hpp"

namespace stagekit {

inline constexpr float kBakedEdge = 260;

struct LiveLight {
    bool followsDay = true;
    float ambient = 1;
    float ground = 1;
    float lamps = 1;
};

inline constexpr LiveLight kConstantLight{
    .followsDay = false, .ambient = 0.8F, .ground = 0.25F, .lamps = 0.5F};

struct BakeQuality {
    std::string_view name;
    float texel;
    int rays;
    int lampRays;
    int bounces;
};

inline constexpr std::array<BakeQuality, 3> kBakeQualities{{
    {"draft", 48, 48, 8, 2},
    {"good", 24, 128, 24, 3},
    {"best", 14, 384, 64, 4},
}};
inline constexpr std::string_view kUsualBake = "good";

[[nodiscard]] const BakeQuality& bakeQuality(std::string_view name);
[[nodiscard]] Model divided(const Model& model, const Matrix& matrix, float longestEdge);
void bakeLight(Room& room, const Daylight& light,
               const BakeQuality& quality = bakeQuality(kUsualBake));
[[nodiscard]] LiveLight liveLight(const Daylight& light);
[[nodiscard]] Daylight behindBakedLight(const Daylight& light);

}  // namespace stagekit
