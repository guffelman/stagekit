#pragma once

#include <nlohmann/json.hpp>
#include <set>
#include <string>

namespace stagekit {

void checkAction(const nlohmann::json& held, const std::string& label);
void checkKey(const nlohmann::json& held, const std::string& label, std::set<std::string>& taken);

}  // namespace stagekit
