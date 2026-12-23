#include "formats/still_animation.hpp"

namespace stagekit {

Bytes stillAnimation() {
    constexpr std::size_t kHeaderSize = 0x20;
    constexpr std::size_t kBlockSize = 0x80;
    constexpr std::size_t kNames = 0x60;
    Writer out;
    out.putText("J3D1btk1");
    out.put<std::uint32_t>(kHeaderSize + kBlockSize);
    out.put<std::uint32_t>(1);
    out.putText("SVR1");
    out.fill(12, 0xFF);
    out.putText("TTK1");
    out.put<std::uint32_t>(kBlockSize);
    out.put<std::uint8_t>(2);
    out.put<std::uint8_t>(0);
    out.put<std::uint16_t>(1);
    out.fill(8);
    for (int table = 0; table < 8; ++table) {
        out.put<std::uint32_t>(kNames);
    }
    out.fill(kHeaderSize + kNames - out.size());
    out.put<std::uint32_t>(0x0000FFFF);
    out.fill(kHeaderSize + kBlockSize - out.size());
    return out.take();
}

}  // namespace stagekit
