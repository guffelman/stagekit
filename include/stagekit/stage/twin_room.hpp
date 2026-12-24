#pragma once

#include <span>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

struct TwinRoom {
    unsigned id = 0;
    unsigned home = 0;
};

[[nodiscard]] Bytes addTwinRooms(ByteView stageLayout, std::span<const TwinRoom> twins);

}  // namespace stagekit
