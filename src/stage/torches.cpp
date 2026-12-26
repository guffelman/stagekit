#include "stagekit/stage/torches.hpp"

#include <algorithm>
#include <array>

namespace stagekit {
namespace {

constexpr unsigned kNoSwitch = 0xFF;
constexpr unsigned kTurnedShift = 8;

}  // namespace

bool Torch::isLit(std::uint32_t params, const std::function<bool(unsigned)>& isOn) const {
    const unsigned number = params & kNoSwitch;
    if (number == kNoSwitch && burnsAlone) {
        return true;
    }
    const unsigned turned = params >> kTurnedShift & turnedBits;
    const bool isTurned = turned != 0 && turned != turnedBits;
    return (number != kNoSwitch && isOn(number)) != isTurned;
}

const Torch* findTorch(std::string_view actor) {
    static const std::array<Torch, 2> kTorches{{
        {.actor = "candlL2",
         .flames = {0x100},
         .height = 135,
         .turnedBits = 0xF,
         .burnsAlone = true},
        {.actor = "fireWd2", .flames = {0x3AD}, .height = 15, .turnedBits = 0xFF},
    }};
    const auto found = std::ranges::find(kTorches, actor, &Torch::actor);
    return found == kTorches.end() ? nullptr : &*found;
}

}  // namespace stagekit
