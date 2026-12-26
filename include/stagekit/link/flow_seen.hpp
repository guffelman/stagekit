#pragma once

#include <string>
#include <string_view>

namespace stagekit {

[[nodiscard]] std::string flowRecorder(std::string_view script, unsigned version);

}  // namespace stagekit
