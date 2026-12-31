#pragma once

#include <string>
#include <string_view>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

[[nodiscard]] std::string encodeBase64(ByteView data);
[[nodiscard]] Bytes decodeBase64(std::string_view text);

}  // namespace stagekit
