#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/utility/math.hpp"

namespace stagekit {

struct PieceActor {
    std::string name;
    std::string list;
    std::uint32_t params = 0;
    Vec3 position;
    std::array<std::int16_t, 3> angle{};
    Vec3 scale{1, 1, 1};
};

[[nodiscard]] const std::vector<PieceActor>& readyPiece(std::string_view name);

}  // namespace stagekit
