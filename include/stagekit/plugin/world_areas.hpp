#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/utility/math.hpp"

namespace stagekit {

struct AreaLevel {
    std::string id;
    std::string title;
    std::string icon;
    std::optional<std::array<float, 3>> color;
};

struct WorldArea {
    std::string id;
    std::string title;
    std::string parent;
    std::string level;
    Vec3 position;
    std::vector<std::vector<Vec3>> outlines;
};

}  // namespace stagekit
