#pragma once

#include <string>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

[[nodiscard]] std::string sha256(ByteView data);

}  // namespace stagekit
