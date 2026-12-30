#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/framework/start_place.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

struct GameView {
    CameraPose camera;
    Vec3 player;
    float hour = 12;
    std::string weather;
    std::optional<float> heading;
};

enum class GameThingKind : std::uint8_t { Vehicle, Person, Object };

struct GameThing {
    std::string id;
    GameThingKind kind = GameThingKind::Object;
    std::string model;
    std::string variation;
    std::string object;
    Vec3 position;
    std::array<float, 4> turn{0, 0, 0, 1};
    Vec3 scale{1, 1, 1};
    Vec3 speed;
    std::optional<std::uint16_t> paletteRow;
};

using EditTicket = std::uint64_t;

struct EditAnswer {
    EditTicket ticket = 0;
    std::string refusal;
};

struct GameMoment {
    std::uint64_t number = 0;
    double seconds = 0;
    GameView view;
    std::string nextWeather;
    float weatherBlend = 0;
    Vec3 wind;
    bool isFrozen = false;
    std::vector<GameThing> things;
    std::size_t leftOut = 0;
    std::vector<EditAnswer> answers;
};

}  // namespace stagekit
