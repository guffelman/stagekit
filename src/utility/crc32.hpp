#pragma once

#include <cstdint>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

[[nodiscard]] std::uint32_t crc32(ByteView data);

}  // namespace stagekit
