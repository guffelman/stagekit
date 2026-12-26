#pragma once

#include <string>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

[[nodiscard]] Bytes stillAnimation();
[[nodiscard]] Bytes rollingAnimation(const std::string& material, std::uint16_t frames);

}  // namespace stagekit
