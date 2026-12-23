#include "stagekit/stage/daylight.hpp"

#include <algorithm>
#include <utility>

#include "stage/light_records.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

constexpr std::uint8_t kFirstGlow = 4;
constexpr std::uint8_t kSkyShown = 8;

Rgb readRgb(const Reader& in, std::size_t at) {
    return {in.at<std::uint8_t>(at), in.at<std::uint8_t>(at + 1), in.at<std::uint8_t>(at + 2)};
}

Reader recordsOf(const Environment& environment, std::string_view tag) {
    const auto found = std::ranges::find(environment.records, tag, &Layout::Chunk::tag);
    if (found == environment.records.end()) {
        fail("the light has no {} records", tag);
    }
    return Reader(found->data);
}

Rgb faded(const Rgb& color, float gray, float brightness) {
    const float middle = static_cast<float>(color[0] + color[1] + color[2]) / 3;
    Rgb out{};
    std::ranges::transform(color, out.begin(), [&](std::uint8_t channel) {
        const float mixed = static_cast<float>(channel) * (1 - gray) + middle * gray;
        return static_cast<std::uint8_t>(mixed * brightness);
    });
    return out;
}

}  // namespace

DayPart overcast(const DayPart& part) {
    DayPart out = part;
    out.sunlight = faded(part.sunlight, 0.6F, 0.45F);
    out.moonlight = faded(part.moonlight, 0.6F, 0.6F);
    out.fog = faded(part.fog, 0.7F, 0.7F);
    out.fogEnd = part.fogStart + (part.fogEnd - part.fogStart) * 0.4F;
    out.sky = faded(part.sky, 0.8F, 0.6F);
    out.horizon = faded(part.horizon, 0.8F, 0.65F);
    out.clouds = faded(part.clouds, 0.8F, 0.55F);
    out.cloudShade = faded(part.cloudShade, 0.8F, 0.45F);
    out.cloudCover = 0xFF;
    return out;
}

Daylight readDaylight(const Environment& environment) {
    const Reader rooms = recordsOf(environment, "Env0");
    const Reader times = recordsOf(environment, "Col0");
    const Reader palettes = recordsOf(environment, "PAL0");
    const Reader skies = recordsOf(environment, "VRB0");
    const std::size_t row = rooms.at<std::uint8_t>(0) * records::kScheduleSize;
    Daylight out;
    for (std::size_t index = 0; index < kDayParts; ++index) {
        const Reader light(palettes.slice(
            times.at<std::uint8_t>(row + index) * records::kPaletteSize, records::kPaletteSize));
        const Reader above(skies.slice(
            light.at<std::uint8_t>(records::palette::kSky) * records::kSkySize, records::kSkySize));
        out.parts[index] = {.sunlight = readRgb(light, records::palette::kSunlight),
                            .moonlight = readRgb(light, records::palette::kMoonlight),
                            .shade = readRgb(light, records::palette::kShade),
                            .actorShade = readRgb(light, records::palette::kActorShade),
                            .fog = readRgb(light, records::palette::kFog),
                            .fogStart = light.at<float>(records::palette::kFogStart),
                            .fogEnd = light.at<float>(records::palette::kFogEnd),
                            .sky = readRgb(above, records::sky::kDome),
                            .horizon = readRgb(above, records::sky::kHorizon),
                            .clouds = readRgb(above, records::sky::kClouds),
                            .cloudShade = readRgb(above, records::sky::kCloudShade),
                            .cloudCover = above.at<std::uint8_t>(records::sky::kCloudCover),
                            .cloudShadow = light.at<std::uint8_t>(records::palette::kCloudShadow),
                            .groundLight = light.at<std::uint8_t>(records::palette::kGroundLight)};
    }
    return out;
}

Environment makeEnvironment(const Daylight& light, Archive::Folders sky) {
    std::array<DayPart, kDayParts * 2> parts{};
    std::ranges::copy(light.parts, parts.begin());
    std::ranges::transform(light.parts, parts.begin() + kDayParts, overcast);
    Writer palettes;
    Writer skies;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const auto slot = static_cast<std::uint8_t>(index);
        const auto glow = static_cast<std::uint8_t>(kFirstGlow + index % kDayParts);
        records::putPalette(parts[index], {.sky = slot, .glow = glow}, palettes);
        records::putSky(parts[index], skies);
    }
    Writer schedules;
    records::putSchedule(0, kDayParts, schedules);
    records::putSchedule(kDayParts, kDayParts, schedules);
    Bytes patterns(kEnvironmentSize, 1);
    patterns.front() = 0;
    Environment out;
    out.records = {{"VRB0", parts.size(), skies.take()},
                   {"Col0", 2, schedules.take()},
                   {"PAL0", parts.size(), palettes.take()},
                   {"Env0", 1, std::move(patterns)}};
    out.files = std::move(sky);
    out.roomFlags = kSkyShown;
    return out;
}

}  // namespace stagekit
