#include "courage/stage/mission.hpp"

#include <nlohmann/json.hpp>

#include "courage/embedded.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

constexpr int kFirstByte = 100;
constexpr int kBytesEach = 2;
constexpr int kMostSteps = 0xFF;

}  // namespace

std::uint16_t missionMark(int mission, int step) {
    static const int kMost = nlohmann::json::parse(courage::embedded::kMissions).at("most");
    if (mission < 1 || mission > kMost) {
        fail("there is no mission {}, only 1 to {}", mission, kMost);
    }
    if (step < 0 || step > kMostSteps) {
        fail("mission {} has no step {}", mission, step);
    }
    const int byte = kFirstByte + kBytesEach * (mission - 1);
    return static_cast<std::uint16_t>(byte << 8 | step);
}

}  // namespace stagekit
