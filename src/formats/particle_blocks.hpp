#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace stagekit::particle {

constexpr std::uint32_t blockKind(std::string_view name) {
    std::uint32_t out = 0;
    for (const char letter : name) {
        out = out << 8U | static_cast<std::uint8_t>(letter);
    }
    return out;
}

inline constexpr std::uint32_t kEmitter = blockKind("BEM1");
inline constexpr std::uint32_t kField = blockKind("FLD1");
inline constexpr std::uint32_t kCurve = blockKind("KFA1");
inline constexpr std::uint32_t kShape = blockKind("BSP1");
inline constexpr std::uint32_t kChange = blockKind("ESP1");
inline constexpr std::uint32_t kCover = blockKind("ETX1");
inline constexpr std::uint32_t kChild = blockKind("SSP1");
inline constexpr std::uint32_t kTextures = blockKind("TDB1");

inline constexpr std::size_t kBlockHeader = 8;

}  // namespace stagekit::particle
