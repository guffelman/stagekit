#pragma once

#include <deque>
#include <vector>

#include "stagekit/stage/room.hpp"

namespace stagekit {

void addLamps(Layout& layout, const Environment& environment, const std::vector<Lamp>& lamps);
[[nodiscard]] std::vector<Layout::Chunk> lampColors(const Environment& environment,
                                                    const std::deque<Room>& rooms,
                                                    std::size_t roomCount);

}  // namespace stagekit
