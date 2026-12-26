#pragma once

#include <span>
#include <vector>

#include "stagekit/formats/model.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit::shapes {

[[nodiscard]] std::vector<Vec3> simplify(std::span<const Vec3> line, float tolerance);
[[nodiscard]] Model barrier(std::span<const Vec3> line, float height);

}  // namespace stagekit::shapes
