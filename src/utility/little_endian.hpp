#pragma once

#include <concepts>
#include <cstdint>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

template <std::unsigned_integral T>
void putLittle(Writer& out, std::size_t value) {
    if (!std::in_range<T>(value)) {
        fail("{} does not fit in {} bytes", value, sizeof(T));
    }
    for (std::size_t shift = 0; shift < 8 * sizeof(T); shift += 8) {
        out.put<std::uint8_t>(value >> shift & 0xFFU);
    }
}

}  // namespace stagekit
