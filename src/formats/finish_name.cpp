#include "formats/finish_name.hpp"

#include <algorithm>
#include <array>

#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

constexpr std::array<std::string_view, 6> kNames{"plain", "decal", "glass",
                                                 "water", "leaf",  "cable"};

}  // namespace

std::string finishName(Finish finish) {
    return std::string(kNames.at(static_cast<std::size_t>(finish)));
}

Finish finishNamed(std::string_view name) {
    const auto found = std::ranges::find(kNames, name);
    if (found == kNames.end()) {
        fail("a material has the unknown finish {}", name);
    }
    return static_cast<Finish>(found - kNames.begin());
}

}  // namespace stagekit
