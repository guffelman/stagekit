#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "stagekit/game/settings.hpp"
#include "stagekit/plugin/game_options.hpp"

namespace stagekit::courage {

inline constexpr std::string_view kSaves = "saves";
inline constexpr std::string_view kSaveExtension = ".gci";

[[nodiscard]] std::string pathIn(const GameSettings& settings, const std::string& key);
[[nodiscard]] std::filesystem::path chosenData(const GameSettings& settings);
[[nodiscard]] GameSettings settingsOf(const GamePlace& place);
[[nodiscard]] std::filesystem::path safeData(const std::filesystem::path& home);
void writeSettings(const std::filesystem::path& home, const GameSettings& settings);

}  // namespace stagekit::courage
