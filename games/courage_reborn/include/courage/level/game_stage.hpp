#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "courage/level/scene.hpp"
#include "stagekit/game/disc.hpp"

namespace stagekit::level {

[[nodiscard]] std::vector<std::string> stageNames(const Disc& disc);
[[nodiscard]] std::optional<unsigned> roomOf(std::string_view file);
[[nodiscard]] Scene openStage(Disc& disc, const std::string& stage);
[[nodiscard]] std::map<unsigned, Placement> roomOffsets(const Scene& scene);

}  // namespace stagekit::level
