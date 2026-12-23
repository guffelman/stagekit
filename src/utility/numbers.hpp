#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace stagekit {

[[nodiscard]] inline std::uint8_t toByte(float share) {
    return static_cast<std::uint8_t>(std::lround(std::clamp(share, 0.0F, 1.0F) * 255));
}

}  // namespace stagekit
