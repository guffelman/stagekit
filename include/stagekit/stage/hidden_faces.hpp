#pragma once

#include <vector>

#include "stagekit/formats/collision.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit {

[[nodiscard]] std::vector<bool> findHiddenFaces(const Collision& collision,
                                                const std::vector<const Model*>& drawn);

}  // namespace stagekit
