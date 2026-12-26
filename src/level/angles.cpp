#include "stagekit/level/angles.hpp"

#include <cmath>
#include <numbers>

namespace stagekit::level {

std::int16_t toAngle(float degrees) {
    return static_cast<std::int16_t>(std::lround(degrees / kDegreesPerUnit));
}

std::int16_t headingOf(const Vec3& direction) {
    return toAngle(std::atan2(direction.x, direction.z) * 180 / std::numbers::pi_v<float>);
}

Vec3 facingOf(std::int16_t heading) {
    const float turn = static_cast<float>(heading) * std::numbers::pi_v<float> / 32768;
    return {std::sin(turn), 0, std::cos(turn)};
}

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
