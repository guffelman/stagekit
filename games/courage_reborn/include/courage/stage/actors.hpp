#pragma once

#include <span>
#include <string_view>

namespace stagekit {

[[nodiscard]] std::span<const std::string_view> actorNames();
[[nodiscard]] bool isActor(std::string_view name);

}  // namespace stagekit
