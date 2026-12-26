#pragma once

#include <nlohmann/json.hpp>

#include "stagekit/game/game_options.hpp"

namespace stagekit {

[[nodiscard]] nlohmann::json optionToJson(const OptionValue& value);
[[nodiscard]] OptionValue readOptionValue(const nlohmann::json& in);

}  // namespace stagekit
