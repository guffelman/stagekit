#include "utility/crc32.hpp"

#include <array>

namespace stagekit {
namespace {

constexpr std::array<std::uint32_t, 256> kCrcTable = [] {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t byte = 0; byte < table.size(); ++byte) {
        table[byte] = byte;
        for (int bit = 0; bit < 8; ++bit) {
            table[byte] = table[byte] >> 1U ^ ((table[byte] & 1U) != 0 ? 0xEDB88320U : 0U);
        }
    }
    return table;
}();

}  // namespace

std::uint32_t crc32(ByteView data) {
    std::uint32_t value = 0xFFFFFFFF;
    for (const std::uint8_t byte : data) {
        value = value >> 8U ^ kCrcTable[(value ^ byte) & 0xFFU];
    }
    return ~value;
}

}  // namespace stagekit
