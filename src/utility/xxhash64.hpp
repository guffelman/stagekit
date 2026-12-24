#pragma once

#include <cstdint>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

[[nodiscard]] std::uint64_t xxHash64(ByteView data);

}  // namespace stagekit
