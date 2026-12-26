#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "courage/stage/stage.hpp"
#include "stagekit/framework/mod_info.hpp"

namespace stagekit {

inline constexpr std::string_view kHostVersion = "0.4.2";
inline constexpr std::string_view kEngineVersion = "1.0.0";

[[nodiscard]] std::string modJson(const ModInfo& mod);
void writeMod(const ModInfo& mod, const Stage& stage, const std::filesystem::path& folder);

}  // namespace stagekit
