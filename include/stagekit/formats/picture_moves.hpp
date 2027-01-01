#pragma once

#include "stagekit/formats/model.hpp"

namespace stagekit {

inline constexpr float kPictureCenter = 0.5F;

[[nodiscard]] bool hasMoves(const Model& model);
[[nodiscard]] Model withMoveNames(Model model);
[[nodiscard]] TextureAnimation movesOf(const Model& named);

}  // namespace stagekit
