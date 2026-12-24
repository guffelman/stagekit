#include "stagekit/stage/exits.hpp"

#include <algorithm>
#include <array>

namespace stagekit {
namespace {

constexpr std::array<ExitBits, 14> kExitBits{{
    {"scnChg", 0, 0xFF},
    {"scnChg2", 0, 0xFF},
    {"kdoor", 25, 0x3F},
    {"ddoor", 25, 0x3F},
    {"bdoor", 25, 0x3F},
    {"pdoor", 4, 0x3F},
    {"L1Bdoor", 25, 0x3F},
    {"L2Bdoor", 25, 0x3F},
    {"L4Bdoor", 25, 0x3F},
    {"L5Bdoor", 25, 0x3F},
    {"L6Bdoor", 25, 0x3F},
    {"L7Bdoor", 25, 0x3F},
    {"L8Bdoor", 25, 0x3F},
    {"L9Bdoor", 25, 0x3F},
}};

}  // namespace

const ExitBits* exitBits(std::string_view actor) {
    const auto found = std::ranges::find(kExitBits, actor, &ExitBits::actor);
    return found != kExitBits.end() ? &*found : nullptr;
}

}  // namespace stagekit
