#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/utility/math.hpp"

namespace stagekit {

using Tone = std::array<float, 3>;

struct AirNear {
    float low = 1;
    float over = 1;
    float far = 1;
    float bend = 1;
    bool operator==(const AirNear&) const = default;
};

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
    float bloom = 0;
    std::optional<float> sunLux;
    std::optional<float> moonLux;
    std::optional<AirNear> airNear;
};

struct Weather {
    std::string name;
    std::vector<WeatherHour> hours;
};

struct SkyLight {
    float hour = 0;
    Vec3 toSun{0, 1, 0};
    Vec3 toMoon{0, 1, 0};
};

struct ExposurePoint {
    float need = 0;
    float stops = 0;
};

struct Exposure {
    std::vector<ExposurePoint> curve;
    float darkCut = 0;
    float brightCut = 0;
    float seconds = 0;
    float lowest = -std::numeric_limits<float>::infinity();
    float highest = std::numeric_limits<float>::infinity();
};

struct Air {
    float planetRadius = 0;
    float height = 0;
    Tone thin{};
    float thinFade = 0;
    Tone haze{};
    Tone hazeLost{};
    float hazeFade = 0;
    float hazeForward = 0;
    Tone ozone{};
    float ozoneHeight = 0;
    float ozoneWidth = 0;
    float nearHigh = 1;
    float nearFrom = 0;
    float nearReach = 10000;
    float glowAgain = 0;
    float glowTurn = 0;
};

enum class ToneCurve : std::uint8_t {
    Fitted,
    FullAces,
};

struct ValueMap {
    Bounds area;
    int width = 0;
    int height = 0;
    std::vector<float> values;
};

enum class PlaceInput : std::uint8_t { Map, HeightAboveSea, HeightAboveGround };

struct PlaceShare {
    PlaceInput input = PlaceInput::Map;
    std::size_t map = 0;
    float from = 0;
    float to = 1;
};

enum class PlaceSetting : std::uint8_t { Ozone, PlanetRadius, MoonLight, LowestExposure };

struct HourValue {
    float hour = 0;
    float value = 0;
};

struct PlaceRule {
    PlaceSetting setting = PlaceSetting::Ozone;
    std::vector<PlaceShare> shares;
    std::vector<HourValue> without;
    std::vector<HourValue> with;
};

struct PlacePath {
    float z = 0;
    std::vector<SkyLight> path;
};

struct LightByPlace {
    std::vector<ValueMap> maps;
    std::vector<PlaceRule> rules;
    std::vector<PlacePath> paths;
};

struct WorldLight {
    std::vector<SkyLight> path;
    std::optional<Exposure> exposure;
    std::optional<Air> air;
    float vignette = 0;
    ToneCurve toneCurve = ToneCurve::Fitted;
    LightByPlace places;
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
