#include "stage/default_environment.hpp"

#include "stagekit/stage/light_records.hpp"

namespace stagekit {
namespace {

constexpr Rgb kActorLight{0x60, 0x60, 0x60};
constexpr Rgb kRoomLight{0x50, 0x50, 0x50};
constexpr Rgb kLampLight{0x60, 0x60, 0x60};
constexpr Rgb kFog{0x40, 0x40, 0x40};
constexpr std::uint8_t kNoWind = 3;

Bytes palette() {
    DayPart part{};
    part.actorShade = kActorLight;
    part.shade = kRoomLight;
    part.sunlight = kLampLight;
    part.moonlight = kLampLight;
    part.fog = kFog;
    part.fogStart = 20000;
    part.fogEnd = 100000;
    part.groundLight = 0;
    part.cloudShadow = 0;
    Writer out;
    records::putPalette(part, {.lamps = kLampLight}, out);
    return out.take();
}

Bytes schedule() {
    Writer out;
    records::putSchedule(0, 1, out);
    return out.take();
}

}  // namespace

Environment defaultEnvironment() {
    Environment out;
    out.wind = kNoWind;
    out.records = {{"VRB0", 1, Bytes(records::kSkySize, 0)},
                   {"Col0", 1, schedule()},
                   {"PAL0", 1, palette()},
                   {"Env0", 1, Bytes(kEnvironmentSize, 0)}};
    return out;
}

}  // namespace stagekit
