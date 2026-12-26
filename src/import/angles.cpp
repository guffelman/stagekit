#include "import/angles.hpp"

#include <cmath>
#include <numbers>

namespace stagekit::importer {
namespace {

constexpr double kGimbalLock = 1e-4;

float toAngleUnits(double radians) {
    return static_cast<float>(radians / std::numbers::pi * kHalfTurn);
}

}  // namespace

Angles toAngles(const Quaternion& rotation, const Angles& last) {
    const auto [x, y, z, w] = rotation;
    const double sine = 2 * (w * y - x * z);
    const double flatX = 1 - 2 * (y * y + z * z);
    const double flatY = 2 * (x * y + w * z);
    const double flat = std::hypot(flatX, flatY);
    if (flat < kGimbalLock) {
        const float roll = toAngleUnits(2 * std::atan2(x, w));
        if (sine > 0) {
            return {roll + last[2], kHalfTurn / 2, last[2]};
        }
        return {roll - last[2], -kHalfTurn / 2, last[2]};
    }
    return {toAngleUnits(std::atan2(2 * (y * z + w * x), 1 - 2 * (x * x + y * y))),
            toAngleUnits(std::atan2(sine, flat)), toAngleUnits(std::atan2(flatY, flatX))};
}

}  // namespace stagekit::importer
