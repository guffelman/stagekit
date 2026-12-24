#pragma once

#include <string_view>

#include "stagekit/framework/log_line.hpp"

namespace stagekit::courage {

[[nodiscard]] LogLine readLogLine(std::string_view line);

}  // namespace stagekit::courage
