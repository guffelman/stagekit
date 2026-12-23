#pragma once

#include <cstddef>

namespace stagekit::kcl {

inline constexpr std::size_t kPoints = 0x00;
inline constexpr std::size_t kNormals = 0x04;
inline constexpr std::size_t kPrisms = 0x08;
inline constexpr std::size_t kOctree = 0x0C;
inline constexpr std::size_t kThickness = 0x10;
inline constexpr std::size_t kOrigin = 0x14;
inline constexpr std::size_t kMasks = 0x20;
inline constexpr std::size_t kShifts = 0x2C;
inline constexpr std::size_t kHeaderSize = 0x38;
inline constexpr std::size_t kPrismSize = 0x10;

}  // namespace stagekit::kcl
