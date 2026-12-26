#pragma once

#include <string_view>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

[[nodiscard]] Bytes decodeBase64(std::string_view text);

}  // namespace stagekit
