#pragma once

#include <nlohmann/json.hpp>
#include <vector>

#include "stagekit/framework/script_info.hpp"

namespace stagekit {

[[nodiscard]] nlohmann::json optionToJson(const OptionValue& value);
[[nodiscard]] OptionValue readOptionValue(const nlohmann::json& in);
[[nodiscard]] nlohmann::json propertiesToJson(const std::vector<ScriptProperty>& properties);

}  // namespace stagekit
