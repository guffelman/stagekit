#pragma once

#include <algorithm>
#include <array>
#include <string_view>

#include "stagekit/utility/error.hpp"

namespace stagekit {

template <typename Value, std::size_t Count>
[[nodiscard]] Value fromName(const std::array<std::string_view, Count>& names,
                             std::string_view kind, std::string_view name) {
    const auto found = std::ranges::find(names, name);
    if (found == names.end()) {
        fail("there is no {} called {}", kind, name);
    }
    return static_cast<Value>(found - names.begin());
}

}  // namespace stagekit
