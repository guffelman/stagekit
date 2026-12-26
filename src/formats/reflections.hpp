#pragma once

#include "stagekit/formats/model.hpp"

namespace stagekit {

inline constexpr std::size_t kShineSlot = 1;
inline constexpr std::size_t kSurroundingsSlot = 2;

[[nodiscard]] Texture surroundings();
void addReflections(Material& material);

}  // namespace stagekit
