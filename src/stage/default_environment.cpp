#include "stage/default_environment.hpp"

namespace stagekit {
namespace {

constexpr std::uint8_t kActorLight = 0x60;
constexpr std::uint8_t kRoomLight = 0x50;
constexpr std::uint8_t kLampLight = 0x60;
constexpr std::uint8_t kFog = 0x40;
constexpr float kFogStart = 20000;
constexpr float kFogEnd = 100000;
constexpr std::size_t kColorSize = 3;
constexpr std::size_t kRoomLights = 4;
constexpr std::size_t kLamps = 6;
constexpr std::size_t kSkyColorSize = 0x15;
constexpr std::size_t kTimesOfDay = 8;
constexpr std::uint8_t kNoWind = 3;

Bytes palette() {
    Writer out;
    out.fill(kColorSize, kActorLight);
    out.fill(kColorSize * kRoomLights, kRoomLight);
    out.fill(kColorSize * kLamps, kLampLight);
    out.fill(kColorSize, kFog);
    out.put<float>(kFogStart);
    out.put<float>(kFogEnd);
    out.fill(5);
    out.fill(3, 0xFF);
    return out.take();
}

Bytes schedule() {
    Writer out;
    out.fill(kTimesOfDay);
    out.put<float>(1);
    return out.take();
}

}  // namespace

Environment defaultEnvironment() {
    Environment out;
    out.wind = kNoWind;
    out.records.push_back({"VRB0", 1, Bytes(kSkyColorSize, 0)});
    out.records.push_back({"Col0", 1, schedule()});
    out.records.push_back({"PAL0", 1, palette()});
    out.records.push_back({"Env0", 1, Bytes(kEnvironmentSize, 0)});
    return out;
}

}  // namespace stagekit
