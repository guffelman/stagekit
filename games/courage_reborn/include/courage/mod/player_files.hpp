#pragma once

#include <string>
#include <string_view>

namespace stagekit {

inline constexpr std::string_view kPlayerSpaceModule = "stagekit_player_space";

[[nodiscard]] bool isPlayerFile(std::string_view path);
// The game loads Link's archives into a space just large enough for its own files. This
// module loads them into the space all other archives use.
[[nodiscard]] std::string playerSpace();

}  // namespace stagekit
