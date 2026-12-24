#pragma once

#include <filesystem>
#include <string_view>

namespace stagekit {

inline constexpr std::string_view kPlayerSpaceModule = "stagekit_player_space";

[[nodiscard]] bool isPlayerFile(std::string_view path);
// The game loads Link's archives into a space just large enough for its own files. The module this
// writes loads them into the space all other archives use.
void writePlayerSpace(const std::filesystem::path& mod);

}  // namespace stagekit
