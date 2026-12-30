#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "stagekit/utility/math.hpp"

namespace stagekit {

struct Scattered {
    std::array<std::uint16_t, 3> place{};
    std::array<std::int8_t, 2> lean{};
    std::array<std::uint8_t, 3> color{255, 255, 255};
    std::uint8_t width = 0;
    std::uint8_t height = 0;
    std::uint8_t turn = 0;
};

struct ScatterPatch {
    std::string model;
    Bounds box;
    std::array<float, 2> sizes{1, 1};
    float nearest = 0;
    float fadeFrom = 0;
    float farthest = 0;
    std::vector<Scattered> pieces;
};

}  // namespace stagekit
