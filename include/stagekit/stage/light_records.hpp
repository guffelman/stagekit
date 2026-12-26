#pragma once

#include "stagekit/stage/daylight.hpp"

namespace stagekit::records {

inline constexpr std::size_t kPaletteSize = 0x34;
inline constexpr std::size_t kSkySize = 0x15;
inline constexpr std::size_t kScheduleSize = 12;
inline constexpr std::size_t kScheduleParts = 8;
inline constexpr std::uint8_t kSkyShown = 8;

namespace palette {

inline constexpr std::size_t kActorShade = 0x00;
inline constexpr std::size_t kShade = 0x03;
inline constexpr std::size_t kSunlight = 0x0F;
inline constexpr std::size_t kMoonlight = 0x12;
inline constexpr std::size_t kFog = 0x21;
inline constexpr std::size_t kFogStart = 0x24;
inline constexpr std::size_t kFogEnd = 0x28;
inline constexpr std::size_t kSky = 0x2C;
inline constexpr std::size_t kGroundLight = 0x2D;
inline constexpr std::size_t kCloudShadow = 0x2E;
inline constexpr std::size_t kShadeAlpha = 0x30;

}  // namespace palette

namespace sky {

inline constexpr std::size_t kDome = 0x00;
inline constexpr std::size_t kCloudTop = 0x03;
inline constexpr std::size_t kClouds = 0x06;
inline constexpr std::size_t kCloudShade = 0x09;
inline constexpr std::size_t kCloudCover = 0x0C;
inline constexpr std::size_t kHorizon = 0x0D;
inline constexpr std::size_t kInnerHorizon = 0x11;

}  // namespace sky

struct PaletteLinks {
    std::uint8_t sky = 0;
    std::uint8_t glow = 0;
    Rgb lamps{};
};

void putPalette(const DayPart& part, const PaletteLinks& links, Writer& out);
void putSky(const DayPart& part, Writer& out);
void putSchedule(std::size_t first, std::size_t count, Writer& out);

}  // namespace stagekit::records
