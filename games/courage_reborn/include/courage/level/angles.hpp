#pragma once

#include "courage/level/scene.hpp"
#include "stagekit/utility/angles.hpp"

namespace stagekit::level {

[[nodiscard]] float yawDegrees(const Object& object);
[[nodiscard]] Object movedBy(const Matrix& way, Object object);

}  // namespace stagekit::level
