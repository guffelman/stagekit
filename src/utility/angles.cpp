#include "stagekit/utility/angles.hpp"

#include <cmath>
#include <numbers>

namespace stagekit {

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

}  // namespace stagekit
