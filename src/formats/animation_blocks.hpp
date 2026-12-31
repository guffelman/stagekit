#pragma once

#include <cstddef>

namespace stagekit {

namespace ank1 {

inline constexpr std::size_t kTracks = 0x14;
inline constexpr std::size_t kScales = 0x18;
inline constexpr std::size_t kAngles = 0x1C;
inline constexpr std::size_t kPositions = 0x20;

}  // namespace ank1

namespace ttk1 {

inline constexpr std::size_t kTrackCount = 0x0C;
inline constexpr std::size_t kPositionCount = 0x12;
inline constexpr std::size_t kTracks = 0x14;
inline constexpr std::size_t kMaterials = 0x18;
inline constexpr std::size_t kNames = 0x1C;
inline constexpr std::size_t kMatrices = 0x20;
inline constexpr std::size_t kCenters = 0x24;
inline constexpr std::size_t kScales = 0x28;
inline constexpr std::size_t kAngles = 0x2C;
inline constexpr std::size_t kPositions = 0x30;

}  // namespace ttk1

namespace pak1 {

inline constexpr std::size_t kNames = 0x20;

}  // namespace pak1

[[nodiscard]] unsigned angleShift(float low, float high);

}  // namespace stagekit
