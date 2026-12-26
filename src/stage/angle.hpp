#pragma once

#include <cmath>
#include <cstdint>

namespace stagekit {

[[nodiscard]] inline std::int16_t toAngle(float degrees) {
    return static_cast<std::int16_t>(std::lround(degrees * 65536 / 360));
}

}  // namespace stagekit
