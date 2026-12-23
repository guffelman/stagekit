#pragma once

#include <filesystem>
#include <map>
#include <string>

namespace stagekit {

using GameSettings = std::map<std::string, std::map<std::string, std::string>>;

[[nodiscard]] GameSettings readGameSettings(const std::filesystem::path& file);
void writeGameSettings(const std::filesystem::path& file, const GameSettings& settings);

}  // namespace stagekit
