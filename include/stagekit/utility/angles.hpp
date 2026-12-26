#pragma once

#include <cstdint>

#include "stagekit/utility/math.hpp"

namespace stagekit {

[[nodiscard]] std::int16_t toAngle(float degrees);
[[nodiscard]] std::int16_t headingOf(const Vec3& direction);
[[nodiscard]] Vec3 facingOf(std::int16_t heading);

}  // namespace stagekit
