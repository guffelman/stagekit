#pragma once

#include <filesystem>
#include <string>

#include "courage/game/game_data.hpp"
#include "courage/level/custom_model.hpp"
#include "courage/level/land.hpp"

namespace stagekit::level {

[[nodiscard]] Look readPaints(const std::filesystem::path& file);
[[nodiscard]] CustomModel landModel(const Land& land, const Look& paints, const std::string& model);

}  // namespace stagekit::level
