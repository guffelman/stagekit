#pragma once

#include <array>

#include "stagekit/utility/vertex.hpp"

namespace stagekit {

[[nodiscard]] std::array<float, 4> toLinear(const Color& color);

}  // namespace stagekit
