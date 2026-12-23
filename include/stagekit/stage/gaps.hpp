#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "stagekit/stage/stage.hpp"

namespace stagekit {

enum class GapKind { InvisibleWall, NoCollision, Backface, Drop };

struct Gap {
    GapKind kind;
    std::string material;
    Vec3 from;
    Vec3 position;
    float depth = 0;
    std::size_t count = 1;
};

[[nodiscard]] std::string_view describe(GapKind kind);
[[nodiscard]] std::vector<Gap> findGaps(const Room& room);

}  // namespace stagekit
