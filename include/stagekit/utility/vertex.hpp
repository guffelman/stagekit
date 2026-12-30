#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "stagekit/utility/math.hpp"

namespace stagekit {

using Color = std::array<std::uint8_t, 4>;

inline constexpr std::size_t kColorSets = 2;
inline constexpr std::size_t kColorChannels = 4;
inline constexpr std::size_t kUvSets = 8;

struct Vertex {
    Vec3 position;
    Vec3 normal;
    std::array<Color, kColorSets> colors{};
    std::array<Vec2, kUvSets> uvs{};
    bool operator==(const Vertex&) const = default;
};

}  // namespace stagekit
