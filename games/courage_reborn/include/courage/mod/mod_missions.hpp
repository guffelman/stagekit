#pragma once

#include <string>
#include <string_view>

namespace stagekit {

void checkMissions(std::string_view missions);
[[nodiscard]] std::string gameMissions(std::string_view missions);

}  // namespace stagekit
