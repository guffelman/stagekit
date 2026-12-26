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
    bool wordsSet = false;

    [[nodiscard]] bool startsAt(const Vec3& place) const;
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

    [[nodiscard]] bool isSwitchOn(unsigned number) const {
        constexpr unsigned kWord = 16;
        return number / kWord < switches.size() &&
               (switches[number / kWord] >> (number % kWord) & 1U) != 0;
    }
    bool operator==(const LiveFlags&) const = default;
};

struct LiveFields {
    std::uint32_t id = 0;
    std::string type;
    std::map<std::size_t, std::vector<std::pair<std::string, std::string>>> parts;

    bool operator==(const LiveFields&) const = default;
};

struct LiveScriptValue {
    std::string name;
    OptionValue value;
    bool fixed = false;

    bool operator==(const LiveScriptValue&) const = default;
};

struct LiveScript {
    std::string name;
    std::vector<LiveScriptValue> values;

    bool operator==(const LiveScript&) const = default;
};

struct LiveScripts {
    std::uint32_t id = 0;
    std::vector<LiveScript> list;

    bool operator==(const LiveScripts&) const = default;
};

struct LiveTest {
    std::string name;
    std::string problem;

    bool operator==(const LiveTest&) const = default;
};

struct LiveTests {
    std::string script;
    std::vector<LiveTest> list;
    bool done = false;

    bool operator==(const LiveTests&) const = default;
};

struct LiveFlow {
    std::string name;
    unsigned version = 0;
    std::map<std::size_t, unsigned> steps;
    std::map<std::pair<std::size_t, std::size_t>, std::string> values;
    std::optional<std::size_t> paused;

    bool operator==(const LiveFlow&) const = default;
};

struct LiveCost {
    std::string name;
    double seconds = 0;
    double slowest = 0;
    unsigned calls = 0;
};

struct LiveProfile {
    unsigned frames = 0;
    double seconds = 0;
    double slowest = 0;
    std::vector<LiveCost> parts;
    std::vector<LiveCost> actors;
    std::vector<LiveCost> scripts;
};

struct LiveModel {
    std::string archive;
    Vec3 origin;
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
    std::string pauseReason;
    std::optional<LivePlayer> player;
    std::optional<LiveStatus> status;
    std::optional<LiveFlags> flags;
    std::optional<LiveFields> fields;
    std::optional<LiveScripts> scripts;
    std::optional<LiveTests> tests;
    std::optional<LiveFlow> flow;
    std::optional<LiveProfile> profile;
    unsigned profilesHeard = 0;
    bool profiling = false;
    bool recording = false;
    std::optional<GameOptions> options;
    std::optional<CameraPose> camera;
    std::vector<LiveActor> actors;
    unsigned actorsHeard = 0;
    unsigned stateHeard = 0;
    unsigned flowHeard = 0;
    std::map<std::uint32_t, std::shared_ptr<const LivePose>> poses;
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
    std::optional<StartSave> save;
    std::string memory;
    std::vector<StageBit> bits;
};

}  // namespace stagekit
