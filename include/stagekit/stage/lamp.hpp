#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

using Rgb = std::array<std::uint8_t, 3>;

inline constexpr std::size_t kMostLamps = 6;
inline constexpr std::size_t kSkyLamps = 2;
inline constexpr float kWidestCone = 90;
inline constexpr float kLampFade = 300;
inline constexpr float kBrightest = 1.2F;
inline constexpr float kReachPerRadius = 316.2F;
inline constexpr std::uint8_t kNoSwitch = 0xFF;
inline constexpr std::size_t kLampSize = 0x20;
inline constexpr std::size_t kLampColorSize = 5;
inline constexpr float kFlameSteps = 50;
inline constexpr std::string_view kLampColors = "LGTC";

struct Lamp {
    Vec3 position;
    Rgb color{0xFF, 0xFF, 0xFF};
    float reach = 1000;
    Vec3 direction{0, -1, 0};
    float cone = 0;
    std::uint8_t onSwitch = kNoSwitch;
    float flame = 0;
    float flameHeight = 1;
};

[[nodiscard]] Lamp moved(Lamp lamp, const Matrix& by);
[[nodiscard]] Bytes packLamps(const std::vector<Lamp>& lamps);
[[nodiscard]] std::vector<Lamp> nearestLamps(std::vector<Lamp> lamps, const Vec3& at,
                                             std::size_t most);

}  // namespace stagekit
