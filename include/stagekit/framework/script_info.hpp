#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/game/game_options.hpp"

namespace stagekit {

using ScriptValues = std::map<std::string, OptionValue>;

struct ScriptProperty {
    std::string name;
    OptionValue value;
    bool operator==(const ScriptProperty&) const = default;
};

struct ScriptInfo {
    std::vector<ScriptProperty> properties;
    std::vector<std::string> links;
    std::vector<std::string> events;
    std::vector<std::string> methods;
    std::vector<std::string> tests;
    bool operator==(const ScriptInfo&) const = default;
};

[[nodiscard]] ScriptInfo readScriptInfo(std::string_view script);

}  // namespace stagekit
