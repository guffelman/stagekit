#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

inline constexpr float kDegreesPerHour = 15;

struct CameraPose {
    Vec3 eye;
    Vec3 target;
    float fovY = 60;
};

struct StartSave {
    unsigned slot = 0;
    Bytes data;
};

struct StageBit {
    std::string kind;
    unsigned number = 0;
    bool on = false;
};

struct StartPlace {
    std::string stage;
    unsigned room = 0;
    unsigned layer = 0;
    Vec3 position;
    std::int16_t angle = 0;
    CameraPose camera;
    float hour = 12;
    std::string weather;
    std::optional<StartSave> save;
    std::string memory;
    std::vector<StageBit> bits;
};

}  // namespace stagekit
