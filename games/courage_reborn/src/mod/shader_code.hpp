#pragma once

#include <string_view>

#include "stagekit/framework/framework.hpp"

namespace stagekit::courage {

[[nodiscard]] bool movesVertices(std::string_view snippet);
[[nodiscard]] ShaderCode shaderCode(std::string_view snippet);

[[nodiscard]] std::string onlyWorld(std::string_view snippet);

}  // namespace stagekit::courage
