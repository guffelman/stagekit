#pragma once

#include <string>
#include <string_view>

namespace stagekit {

void checkMenu(std::string_view menu);
[[nodiscard]] std::string menuSettings(std::string_view menu);

}  // namespace stagekit
