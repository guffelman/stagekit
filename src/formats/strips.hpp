#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace stagekit::model {

std::vector<std::vector<std::size_t>> stripsOf(std::span<const std::size_t> triangles);
std::vector<std::vector<std::size_t>> stripsInOrder(std::span<const std::size_t> triangles);

}  // namespace stagekit::model
