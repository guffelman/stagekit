#pragma once

#include <cstdint>
#include <string_view>

namespace stagekit {

struct ExitBits {
    std::string_view actor;
    unsigned shift = 0;
    std::uint32_t mask = 0;
};

[[nodiscard]] const ExitBits* exitBits(std::string_view actor);

}  // namespace stagekit
