#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace stagekit {

[[nodiscard]] std::string lower(std::string_view text);
[[nodiscard]] std::string jsonText(std::string_view text);
[[nodiscard]] std::uint16_t nameHash(std::string_view name);

}  // namespace stagekit
