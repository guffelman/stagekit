#include "stagekit/stage/actors.hpp"

#include <algorithm>
#include <vector>

#include "utility/embedded.hpp"

namespace stagekit {
namespace {

std::vector<std::string_view> readNames(std::string_view list) {
    std::vector<std::string_view> out;
    while (!list.empty()) {
        const std::size_t end = list.find('\n');
        out.push_back(list.substr(0, end));
        list.remove_prefix(end + 1);
    }
    return out;
}

}  // namespace

std::span<const std::string_view> actorNames() {
    static const std::vector<std::string_view> names = readNames(embedded::kActors);
    return names;
}

bool isActor(std::string_view name) { return std::ranges::binary_search(actorNames(), name); }

}  // namespace stagekit
