#pragma once

#include <string>
#include <string_view>

#include "stagekit/plugin/asset.hpp"

namespace stagekit {

[[nodiscard]] std::string finishName(Finish finish);
[[nodiscard]] Finish finishNamed(std::string_view name);

}  // namespace stagekit
