#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "stagekit/plugin/asset.hpp"
#include "stagekit/plugin/far_lights.hpp"
#include "stagekit/plugin/weather.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

struct FarWindow {
    Vec3 corner;
    std::array<std::uint16_t, 3> across{};
    std::array<std::uint16_t, 3> up{};
    std::uint16_t building = 0;
    std::uint8_t picture = 0;
    std::uint8_t color = 0;
    std::uint8_t glass = 0;
    std::uint8_t delay = 0;
    bool alwaysOn = false;
    bool switchColor = false;
};
static_assert(sizeof(FarWindow) == 32);

struct FarWindowBuilding {
    Vec3 from;
    float start = 0;
    float full = 0;
    std::uint16_t lightSwitch = kAlwaysOn;
    std::uint16_t spare = 0;
};
static_assert(sizeof(FarWindowBuilding) == 24);

struct FarWindows {
    std::vector<FarWindow> windows;
    std::vector<FarWindowBuilding> buildings;
};

struct FarWindowRules {
    AssetPicture pictures;
    int columns = 1;
    int rows = 1;
    float picturePower = 1;
    std::vector<Tone> colors;
    std::vector<Tone> glass;
    float glassDepth = 0;
    float glassDepthMost = 0;
    float strength = 1;
    float end = 0;
    float growFrom = 0;
    float growMost = 1;
    float standOff = 0;
};

}  // namespace stagekit
