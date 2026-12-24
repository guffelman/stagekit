#pragma once

#include <filesystem>
#include <string>

#include "stagekit/framework/mod.hpp"

namespace stagekit::courage {

inline constexpr std::string_view kLogName = "stagekit";

[[nodiscard]] std::string mainScript(const Mod& mod);
void writeMod(const Mod& mod, const std::filesystem::path& folder);

}  // namespace stagekit::courage
