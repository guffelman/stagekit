#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/plugin/weather.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

inline constexpr std::uint8_t kEveryDirection = 255;
inline constexpr std::uint16_t kAlwaysOn = 65535;
inline constexpr std::uint16_t kNoNearObject = 65535;

struct FarLight {
    Vec3 position;
    std::array<std::uint8_t, 3> color{255, 255, 255};
    std::uint8_t direction = kEveryDirection;
    std::uint16_t strength = 0;
    std::uint8_t kind = 0;
    std::uint8_t spare = 0;
    std::uint16_t lightSwitch = kAlwaysOn;
    std::uint16_t nearObject = kNoNearObject;
};
static_assert(sizeof(FarLight) == 24);

struct FarLightObject {
    std::string region;
    std::string object;
};

struct FarLights {
    std::vector<FarLight> lights;
    std::vector<FarLightObject> objects;
};

struct FarLightKind {
    float start = 0;
    float full = 0;
    float end = 0;
    float dayEnd = 0;
    float dayFrom = 0;
    float dayTo = 0;
    float innerConeNear = 180;
    float outerConeNear = 180;
    float innerConeFar = 180;
    float outerConeFar = 180;
    float coneNear = 0;
    float coneFar = 0;
};

struct LightStep {
    int minute = 0;
    float strength = 1;
    std::optional<Tone> color;
    int spread = 0;
};

struct LightSwitch {
    std::string name;
    std::vector<LightStep> steps;
};

struct Twinkle {
    float amount = 0;
    float start = 0;
    float full = 0;
    float speed = 0;
};

struct FarLightRules {
    std::vector<FarLightKind> kinds;
    std::vector<Vec3> directions;
    std::vector<LightSwitch> switches;
    float size = 0;
    float strength = 1;
    float lossPerMeter = 0;
    float distancePower = 2;
    float softness = 1;
    Twinkle twinkle;
};

}  // namespace stagekit
