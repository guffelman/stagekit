#pragma once

#include <string_view>

#include "stagekit/framework/options.hpp"
#include "stagekit/game/settings.hpp"

namespace stagekit {

[[nodiscard]] GameOptions knownOptions();
[[nodiscard]] GameOptions readOptions(std::string_view menu, std::string_view values);
void readConfig(GameOptions& options, const GameSettings& settings);
void writeConfig(GameSettings& settings, std::string_view id, const OptionValue& value);

}  // namespace stagekit
