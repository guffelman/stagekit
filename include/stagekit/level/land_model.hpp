#pragma once

#include <filesystem>
#include <string>

#include "stagekit/game/game_data.hpp"
#include "stagekit/level/custom_model.hpp"
#include "stagekit/level/land.hpp"

namespace stagekit::level {

[[nodiscard]] Look readPaints(const std::filesystem::path& file);
[[nodiscard]] CustomModel landModel(const Land& land, const Look& paints, const std::string& model);

}  // namespace stagekit::level
