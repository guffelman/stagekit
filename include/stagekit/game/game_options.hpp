#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "stagekit/game/settings.hpp"

namespace stagekit {

using OptionValue = std::variant<bool, double, std::string>;

struct OptionChoice {
    OptionValue value;
    std::string label;
};

struct OptionRange {
    double least = 0;
    double most = 0;
    double step = 0;
};

struct Option {
    std::string id;
    std::string label;
    std::string help;
    std::string note;
    std::string heading;
    std::vector<OptionChoice> choices;
    std::optional<OptionRange> range;
    std::string unit;
    OptionValue value;
    bool needsGame = false;
};

struct OptionGroup {
    std::string title;
    std::vector<Option> options;
};

using GameOptions = std::vector<OptionGroup>;

inline constexpr std::string_view kSaveOption = "save.";

[[nodiscard]] std::string optionTitle(std::string_view id);
[[nodiscard]] GameOptions knownOptions();
[[nodiscard]] GameOptions readOptions(std::string_view menu, std::string_view values);
void readConfig(GameOptions& options, const GameSettings& settings);
void writeConfig(GameSettings& settings, std::string_view id, const OptionValue& value);
[[nodiscard]] Option* findOption(GameOptions& options, std::string_view id);

}  // namespace stagekit
