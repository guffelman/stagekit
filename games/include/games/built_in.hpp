#pragma once

#include "stagekit/framework/framework.hpp"
#include "stagekit/plugin/formats.hpp"

namespace stagekit {

[[nodiscard]] Frameworks builtInFrameworks();
[[nodiscard]] Formats builtInFormats();

}  // namespace stagekit
