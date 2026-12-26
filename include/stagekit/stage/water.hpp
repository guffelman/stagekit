#pragma once

#include "stagekit/formats/collision.hpp"

namespace stagekit {

struct WaterDepth {
    static constexpr float kSwim = 140;

    float deepest = 0;
    bool hasWayOut = false;

    [[nodiscard]] bool canSwim() const { return deepest > kSwim; }
};

[[nodiscard]] WaterDepth measureWater(const Collision& room, const Bounds& area);

}  // namespace stagekit
