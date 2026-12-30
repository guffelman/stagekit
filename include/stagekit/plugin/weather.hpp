#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "stagekit/utility/math.hpp"

namespace stagekit {

using Tone = std::array<float, 3>;

struct WeatherHour {
    float hour = 0;
    Tone lightTint{1, 1, 1};
    float light = 1;
    Tone skyTint{1, 1, 1};
    float shade = 1;
    float haze = 1;
    float clouds = 0;
    float fog = 0;
    float fogHeight = 0;
    float fogFade = 100;
    float rain = 0;
};

struct Weather {
    std::string name;
    std::vector<WeatherHour> hours;
};

struct PlaceLamp {
    Vec3 position;
    Tone color{1, 1, 1};
    float reach = 10;
    Vec3 direction{0, -1, 0};
    float innerCone = 180;
    float outerCone = 180;
    std::uint32_t hours = 0xFFFFFF;

    [[nodiscard]] bool isLit(float hour) const {
        return (hours >> (static_cast<unsigned>(hour) % 24) & 1U) != 0;
    }
};

}  // namespace stagekit
