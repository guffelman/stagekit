#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "stagekit/formats/model.hpp"

namespace stagekit {

using TriangleIds = std::vector<std::vector<std::uint32_t>>;

[[nodiscard]] TriangleIds splitEdges(Model& model, std::span<const std::uint32_t> edges);
void drawSolidFirst(Model& model, std::size_t material, std::size_t colorSet);

}  // namespace stagekit
