#pragma once

#include <map>
#include <string>
#include <vector>

#include "stagekit/game/disc.hpp"
#include "stagekit/level/scene.hpp"

namespace stagekit::level {

[[nodiscard]] std::vector<std::string> stageNames(const Disc& disc);
[[nodiscard]] Scene openStage(Disc& disc, const std::string& stage);
[[nodiscard]] std::map<unsigned, Placement> roomOffsets(const Scene& scene);

}  // namespace stagekit::level
