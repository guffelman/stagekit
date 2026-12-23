#pragma once

#include <array>
#include <vector>

#include "stagekit/game/game_data.hpp"

namespace stagekit {

inline constexpr std::size_t kMixedTextures = 5;

using TextureShares = std::array<float, kMixedTextures>;

[[nodiscard]] Look mixedLook(std::vector<Texture> textures);
[[nodiscard]] Color mixColor(const TextureShares& shares);

}  // namespace stagekit
