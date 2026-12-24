#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "stagekit/game/game_options.hpp"
#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

struct LiveActor {
    std::uint32_t id = 0;
    std::string name;
    std::uint32_t params = 0;
    std::uint16_t setId = 0xFFFF;
    int room = -1;
    Vec3 position;
    std::array<std::int16_t, 3> angle{};
    Vec3 home;
    Vec3 scale{1, 1, 1};
};

struct CameraPose {
    Vec3 eye;
    Vec3 target;
    float fovY = 60;
};

struct LivePlayer {
    std::uint32_t id = 0;
    Vec3 position;
    std::int16_t angle = 0;
};

struct LiveStatus {
    std::map<std::string, unsigned> numbers;
    std::vector<std::uint8_t> items;
    bool wolf = false;

    bool operator==(const LiveStatus&) const = default;
};

struct LivePoint {
    int room = -1;
    std::size_t path = 0;
    std::size_t point = 0;
    std::uint32_t values = 0;
    Vec3 position;
};

struct LiveFlags {
    std::vector<std::uint16_t> events;
    std::vector<std::uint16_t> switches;
    int room = -1;

    bool operator==(const LiveFlags&) const = default;
};

struct LiveFields {
    std::uint32_t id = 0;
    std::string type;
    std::map<std::size_t, std::vector<std::pair<std::string, std::string>>> parts;

    bool operator==(const LiveFields&) const = default;
};

struct LiveModel {
    std::string archive;
    std::size_t entry = 0;
    std::uint64_t visibleShapes = 0;
    std::vector<Matrix> bones;
};

struct LivePose {
    std::uint32_t frame = 0;
    std::vector<LiveModel> models;
};

struct LiveGame {
    std::string stage;
    int room = -1;
    int layer = -1;
    float hour = 12;
    bool frozen = false;
    std::optional<LivePlayer> player;
    std::optional<LiveStatus> status;
    std::optional<LiveFlags> flags;
    std::optional<LiveFields> fields;
    std::optional<GameOptions> options;
    std::optional<CameraPose> camera;
    std::vector<LiveActor> actors;
    unsigned actorsHeard = 0;
    unsigned stateHeard = 0;
    std::map<std::uint32_t, std::shared_ptr<const LivePose>> poses;
};

struct StartSave {
    unsigned slot = 0;
    Bytes data;
};

struct StartPlace {
    std::string stage;
    unsigned room = 0;
    unsigned layer = 0;
    Vec3 position;
    std::int16_t angle = 0;
    CameraPose camera;
    float hour = 12;
    std::optional<StartSave> save;
};

}  // namespace stagekit
