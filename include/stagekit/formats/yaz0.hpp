#pragma once

#include "stagekit/utility/bytes.hpp"

namespace stagekit::yaz0 {

[[nodiscard]] bool isCompressed(ByteView data);
[[nodiscard]] Bytes decompress(ByteView data);
[[nodiscard]] Bytes decompressIfNeeded(ByteView data);

}  // namespace stagekit::yaz0
