#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "stagekit/game/game_data.hpp"

namespace stagekit {

using Rgb = std::array<std::uint8_t, 3>;

struct DayPart {
    Rgb sunlight{};
    Rgb moonlight{};
    Rgb shade{};
    Rgb actorShade{};
    Rgb fog{};
    float fogStart = 20000;
    float fogEnd = 100000;
    Rgb sky{};
    Rgb horizon{};
    Rgb clouds{};
    Rgb cloudShade{};
    std::uint8_t cloudCover = 0;
    std::uint8_t cloudShadow = 0;
    std::uint8_t groundLight = 100;
    bool operator==(const DayPart&) const = default;
};

inline constexpr std::size_t kDayParts = 6;
inline constexpr float kDegreesPerHour = 15;

struct Daylight {
    std::array<DayPart, kDayParts> parts{};
    bool operator==(const Daylight&) const = default;
};

[[nodiscard]] DayPart overcast(const DayPart& part);
[[nodiscard]] Daylight readDaylight(const Environment& environment);
[[nodiscard]] Environment makeEnvironment(const Daylight& light, Archive::Folders sky);

}  // namespace stagekit
