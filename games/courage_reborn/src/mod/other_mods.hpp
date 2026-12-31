#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "courage/stage/mod.hpp"

namespace stagekit::courage {

void requireOwnFiles(const std::filesystem::path& mod);
[[nodiscard]] ModInfo readMod(const std::filesystem::path& folder);
[[nodiscard]] std::vector<std::filesystem::path> modFiles(const std::filesystem::path& folder);
[[nodiscard]] std::vector<std::string> modClaims(const std::filesystem::path& folder);
void packMod(const std::filesystem::path& folder, const std::filesystem::path& file);
void copyMod(const std::filesystem::path& folder, const std::filesystem::path& mods);

}  // namespace stagekit::courage
