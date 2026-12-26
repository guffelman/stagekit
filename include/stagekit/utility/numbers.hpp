#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace stagekit {

[[nodiscard]] inline std::uint8_t toByte(float share) {
    return static_cast<std::uint8_t>(std::lround(std::clamp(share, 0.0F, 1.0F) * 255));
}

[[nodiscard]] inline std::uint8_t toSrgb(float linear) {
    const float value = std::clamp(linear, 0.0F, 1.0F);
    const float srgb =
        value <= 0.0031308F ? value * 12.92F : 1.055F * std::pow(value, 1 / 2.4F) - 0.055F;
    return toByte(srgb);
}

}  // namespace stagekit
