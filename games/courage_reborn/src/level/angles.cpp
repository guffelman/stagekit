#include "courage/level/angles.hpp"

namespace stagekit::level {

float yawDegrees(const Object& object) {
    return static_cast<float>(object.angle[1]) * kDegreesPerUnit;
}

Object movedBy(const Matrix& way, Object object) {
    const std::int16_t turn = headingOf(way.direction({0, 0, 1}));
    object.position = way.point(object.position);
    object.angle[1] = static_cast<std::int16_t>(object.angle[1] + turn);
    return object;
}

}  // namespace stagekit::level
