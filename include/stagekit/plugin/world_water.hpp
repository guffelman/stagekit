#pragma once

#include <array>
#include <string>
#include <vector>

#include "stagekit/utility/math.hpp"

namespace stagekit {

struct WaterTriangle {
    std::array<std::array<float, 2>, 3> points{};
};

struct WaterColors {
    Bounds area;
    int width = 0;
    int height = 0;
    std::vector<std::array<float, 3>> color;
    std::vector<std::array<float, 3>> clearDepth;
};

struct WorldWater {
    std::string id;
    float height = 0;
    std::array<float, 3> color{};
    std::array<float, 3> clearDepth{};
    std::vector<WaterTriangle> surface;
    bool isEndless = false;
};

}  // namespace stagekit
