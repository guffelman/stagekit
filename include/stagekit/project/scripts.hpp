#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/framework/script_place.hpp"

namespace stagekit {

inline constexpr std::string_view kStageScript = "stage";
inline constexpr std::string_view kItemUses = "uses";
inline constexpr std::string_view kPlugins = "plugins";
inline constexpr std::string_view kTools = "tools";
inline constexpr std::string_view kRigs = "rigs";
inline constexpr std::string_view kTests = "tests";

void sortPlaces(std::vector<ScriptPlace>& places);
[[nodiscard]] std::filesystem::path scriptFile(const std::filesystem::path& folder,
                                               std::string_view name);
[[nodiscard]] std::vector<std::string> scriptsIn(const std::filesystem::path& folder);
[[nodiscard]] std::map<std::string, std::string> readScripts(const std::filesystem::path& folder);
[[nodiscard]] std::string createScript(const std::filesystem::path& folder,
                                       const std::string& title, std::string_view text);
[[nodiscard]] std::string shareScript(const std::filesystem::path& folder, const std::string& title,
                                      std::string_view text);
void createStageScript(const std::filesystem::path& folder, std::string_view text);
void createNamedScript(const std::filesystem::path& folder, const std::string& name,
                       std::string_view text);

}  // namespace stagekit
