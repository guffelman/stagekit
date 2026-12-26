#pragma once

#include <cstdint>

#include "stagekit/level/scene.hpp"

namespace stagekit::level {

[[nodiscard]] std::int16_t toAngle(float degrees);
[[nodiscard]] std::int16_t headingOf(const Vec3& direction);
[[nodiscard]] Vec3 facingOf(std::int16_t heading);
[[nodiscard]] float yawDegrees(const Object& object);
[[nodiscard]] Object movedBy(const Matrix& way, Object object);

}  // namespace stagekit::level
