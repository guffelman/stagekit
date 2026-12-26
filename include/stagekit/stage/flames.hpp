#pragma once

#include <vector>

#include "stagekit/formats/model.hpp"
#include "stagekit/stage/lamp.hpp"

namespace stagekit {

inline constexpr float kFlameUnit = 2.4F;
inline constexpr float kFlameHalo = 4;

[[nodiscard]] Model flameModel(const std::vector<Lamp>& lamps);
[[nodiscard]] Model stillFlame();
[[nodiscard]] bool isFlame(const Mesh& mesh);
[[nodiscard]] Bytes flameAnimation();

}  // namespace stagekit
