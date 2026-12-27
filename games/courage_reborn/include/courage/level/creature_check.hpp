#pragma once

#include <string>
#include <vector>

#include "courage/mod/creature_moves.hpp"
#include "stagekit/import/creature.hpp"

namespace stagekit::level {

struct BladeFrame {
    std::vector<Vec3> points;
    float reach = 0;
    float lowest = 0;
};

[[nodiscard]] std::vector<BladeFrame> followBlades(const Creature& creature,
                                                   const std::vector<float>& motion, float scale);
[[nodiscard]] std::vector<std::string> creatureProblems(const Creature& creature,
                                                        const CreatureMoves& moves, float scale);

}  // namespace stagekit::level
