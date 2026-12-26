#include "stagekit/link/live_game.hpp"

#include <cmath>

namespace stagekit {

bool LiveActor::startsAt(const Vec3& place) const {
    constexpr float kSame = 1;
    constexpr float kDrop = 200;
    return std::fabs(home.x - place.x) < kSame && std::fabs(home.z - place.z) < kSame &&
           std::fabs(home.y - place.y) < kDrop;
}

}  // namespace stagekit
