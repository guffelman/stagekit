#pragma once

#include <map>
#include <string>
#include <vector>

#include "courage/level/scene.hpp"
#include "stagekit/game/disc.hpp"

namespace stagekit::level {

[[nodiscard]] std::vector<std::string> stageNames(const Disc& disc);
[[nodiscard]] Scene openStage(Disc& disc, const std::string& stage);
[[nodiscard]] std::map<unsigned, Placement> roomOffsets(const Scene& scene);

}  // namespace stagekit::level
