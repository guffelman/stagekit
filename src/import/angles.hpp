#pragma once

#include <array>

#include "import/quaternion.hpp"

namespace stagekit::importer {

inline constexpr float kHalfTurn = 32768;

using Angles = std::array<float, 3>;

[[nodiscard]] Angles toAngles(const Quaternion& rotation, const Angles& last = {});

}  // namespace stagekit::importer
