#include "stagekit/stage/light_records.hpp"

#include <algorithm>

namespace stagekit::records {
namespace {

constexpr std::size_t kScheduleParts = 8;
constexpr std::size_t kGroundShades = 4;
constexpr std::size_t kLamps = 4;
constexpr float kChangeRate = 1;

}  // namespace

void putPalette(const DayPart& part, const PaletteLinks& links, Writer& out) {
    out.putBytes(part.actorShade);
    for (std::size_t slot = 0; slot < kGroundShades; ++slot) {
        out.putBytes(part.shade);
    }
    out.putBytes(part.sunlight);
    out.putBytes(part.moonlight);
    for (std::size_t lamp = 0; lamp < kLamps; ++lamp) {
        out.putBytes(links.lamps);
    }
    out.putBytes(part.fog);
    out.put<float>(part.fogStart);
    out.put<float>(part.fogEnd);
    out.put<std::uint8_t>(links.sky);
    out.put<std::uint8_t>(part.groundLight);
    out.put<std::uint8_t>(part.cloudShadow);
    out.fill(1);
    out.put<std::uint8_t>(links.glow);
    out.fill(kGroundShades - 1, 0xFF);
}

void putSky(const DayPart& part, Writer& out) {
    out.putBytes(part.sky);
    out.putBytes(part.clouds);
    out.putBytes(part.clouds);
    out.putBytes(part.cloudShade);
    out.put<std::uint8_t>(part.cloudCover);
    out.putBytes(part.horizon);
    out.fill(1, 0xFF);
    out.putBytes(part.horizon);
    out.fill(1, 0xFF);
}

void putSchedule(std::size_t first, std::size_t count, Writer& out) {
    for (std::size_t part = 0; part < kScheduleParts; ++part) {
        out.put<std::uint8_t>(first + std::min(part, count - 1));
    }
    out.put<float>(kChangeRate);
}

}  // namespace stagekit::records
