#pragma once

#include <cstdlib>
#include <memory>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

struct Free {
    void operator()(void* memory) const { std::free(memory); }
};

inline Bytes takeBytes(void* memory, std::size_t size) {
    const std::unique_ptr<void, Free> owner(memory);
    const auto* const first = static_cast<const std::uint8_t*>(memory);
    return {first, first + size};
}

}  // namespace stagekit
