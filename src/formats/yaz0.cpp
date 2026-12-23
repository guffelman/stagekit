#include "stagekit/formats/yaz0.hpp"

#include <confluence/yaz0.h>

#include "utility/c_memory.hpp"

namespace stagekit::yaz0 {

bool isCompressed(ByteView data) { return gc_yaz0_is_compressed(data.data(), data.size()) != 0; }

Bytes decompress(ByteView data) {
    std::uint8_t* out = nullptr;
    std::size_t size = 0;
    if (gc_yaz0_decompress(data.data(), data.size(), &out, &size) != 0) {
        fail("not a Yaz0 file, or a damaged one");
    }
    return takeBytes(out, size);
}

Bytes decompressIfNeeded(ByteView data) {
    return isCompressed(data) ? decompress(data) : Bytes(data.begin(), data.end());
}

}  // namespace stagekit::yaz0
