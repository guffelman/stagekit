#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace stagekit {

template <typename T>
std::size_t findOrAdd(std::vector<T>& list, const T& item) {
    const auto index = static_cast<std::size_t>(std::ranges::find(list, item) - list.begin());
    if (index == list.size()) {
        list.push_back(item);
    }
    return index;
}

}  // namespace stagekit
