#include "link/messages.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <format>
#include <map>
#include <string>
#include <utility>

#include "stagekit/framework/option_json.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::link {
namespace {

using nlohmann::json;

constexpr std::size_t kMovementFields = 7;

std::string toHex(ByteView data) {
    std::string out;
    for (const std::uint8_t byte : data) {
        out += std::format("{:02x}", byte);
    }
    return out;
}

Vec3 toPoint(const json& in, std::size_t first = 0) {
    return {in.at(first).get<float>(), in.at(first + 1).get<float>(),
            in.at(first + 2).get<float>()};
}

std::int16_t toAngle(const json& in) { return static_cast<std::int16_t>(in.get<double>()); }

struct LookRecord {
    std::uint32_t actor;
    std::uint32_t frame;
    std::array<std::uint32_t, 2> visible;
    Vec3 origin;
    std::uint16_t joints;
    std::uint16_t entry;
    std::array<char, 16> archive;
};
static_assert(sizeof(LookRecord) == 48 && std::endian::native == std::endian::little);

using BoneCells = std::array<float, 12>;

template <typename T>
T take(std::string_view& bytes) {
    if (bytes.size() < sizeof(T)) {
        fail("the game sent half a model");
    }
    T out;
    std::memcpy(&out, bytes.data(), sizeof(T));
    bytes.remove_prefix(sizeof(T));
    return out;
}

LiveModel readModel(const LookRecord& record, std::string_view& bytes) {
    const auto end = std::ranges::find(record.archive, '\0');
    LiveModel out{.archive = std::string(record.archive.begin(), end),
                  .origin = record.origin,
                  .entry = record.entry,
                  .visibleShapes = std::uint64_t{record.visible[1]} << 32U | record.visible[0]};
    out.bones.reserve(record.joints);
    for (unsigned joint = 0; joint < record.joints; ++joint) {
        const auto cells = take<BoneCells>(bytes);
        const auto column = [&](std::size_t index) {
            return Vec3{cells[index], cells[index + 4], cells[index + 8]};
        };
        out.bones.emplace_back(column(0), column(1), column(2), column(3) - record.origin);
    }
    return out;
}

}  // namespace

json toJson(const Vec3& point) { return {point.x, point.y, point.z}; }

json toJson(const LiveActor& actor) {
    return {{"name", actor.name},   {"params", actor.params},
            {"room", actor.room},   {"position", toJson(actor.position)},
            {"angle", actor.angle}, {"scale", toJson(actor.scale)},
            {"set", actor.setId},   {"wordsSet", actor.wordsSet}};
}

json toJson(const StartPlace& place) {
    json out{{"stage", place.stage},
             {"room", place.room},
             {"layer", place.layer},
             {"position", toJson(place.position)},
             {"angle", place.angle},
             {"eye", toJson(place.camera.eye)},
             {"target", toJson(place.camera.target)},
             {"time", place.hour * kDegreesPerHour},
             {"bits", json::array()}};
    for (const auto& [kind, number, on] : place.bits) {
        out["bits"].push_back({{"kind", kind}, {"number", number}, {"on", on}});
    }
    if (place.save) {
        out["save"] = {{"slot", place.save->slot}, {"data", toHex(place.save->data)}};
    }
    if (!place.memory.empty()) {
        out["memory"] = place.memory;
    }
    return out;
}

json toJson(const LivePoint& point) {
    json values = json::array();
    for (const unsigned shift : {24U, 16U, 8U, 0U}) {
        values.push_back(point.values >> shift & 0xFFU);
    }
    return {{"room", point.room},
            {"path", point.path},
            {"point", point.point},
            {"values", std::move(values)},
            {"position", toJson(point.position)}};
}

bool describesActor(const json& in) { return in.size() > kMovementFields; }

void readActor(const json& in, LiveActor& out) {
    out.id = in.at(0).get<std::uint32_t>();
    out.position = toPoint(in, 1);
    out.angle = {toAngle(in.at(4)), toAngle(in.at(5)), toAngle(in.at(6))};
    if (describesActor(in)) {
        out.name = in.at(7).get<std::string>();
        out.params = in.at(8).get<std::uint32_t>();
        out.setId = in.at(9).get<std::uint16_t>();
        out.room = in.at(10).get<int>();
        out.home = toPoint(in, 11);
        out.scale = toPoint(in, 14);
    }
}

void readState(const json& in, LiveGame& out) {
    const std::string stage = in.value("stage", "");
    if (stage != out.stage) {
        out.actors.clear();
        out.poses.clear();
        out.layer = -1;
    }
    out.stage = stage;
    out.room = in.value("room", -1);
    out.layer = in.value("layer", out.layer);
    out.hour = in.value("time", out.hour * kDegreesPerHour) / kDegreesPerHour;
    out.frozen = in.value("frozen", false);
    out.profiling = in.value("profiling", false);
    out.recording = in.value("recording", false);
    out.pauseReason = in.value("reason", "");
    out.player.reset();
    if (const auto link = in.find("link"); link != in.end()) {
        out.player =
            LivePlayer{in.at("linkId").get<std::uint32_t>(), toPoint(*link), toAngle(link->at(3))};
    }
    out.camera.reset();
    if (in.contains("eye")) {
        out.camera =
            CameraPose{toPoint(in.at("eye")), toPoint(in.at("target")), in.at("fovy").get<float>()};
    }
}

LiveStatus readStatus(const json& in) {
    LiveStatus out;
    for (const auto& [name, value] : in.items()) {
        if (value.is_number()) {
            out.numbers[name] = value.get<unsigned>();
        }
    }
    out.items = in.at("items").get<std::vector<std::uint8_t>>();
    out.wolf = in.at("wolf").get<bool>();
    return out;
}

LiveFlags readFlags(const json& in) {
    return {.events = in.at("events").get<std::vector<std::uint16_t>>(),
            .switches = in.at("switches").get<std::vector<std::uint16_t>>(),
            .room = in.at("room").get<int>()};
}

LiveFields readFields(const json& in, std::optional<LiveFields> out) {
    const auto id = in.at("id").get<std::uint32_t>();
    if (!out || out->id != id) {
        out = LiveFields{.id = id, .type = in.at("class").get<std::string>()};
    }
    in.at("values").get_to(out->parts[in.at("part").get<std::size_t>()]);
    return *std::move(out);
}

LiveScripts readScripts(const json& in) {
    LiveScripts out{.id = in.at("id").get<std::uint32_t>()};
    for (const json& script : in.at("list")) {
        LiveScript& added = out.list.emplace_back(script.at("name").get<std::string>());
        for (const json& value : script.at("values")) {
            added.values.push_back({.name = value.at(0).get<std::string>(),
                                    .value = readOptionValue(value.at(1)),
                                    .fixed = value.size() > 2});
        }
    }
    return out;
}

LiveTests readTests(const json& in) {
    LiveTests out{.script = in.at("script").get<std::string>(), .done = in.at("done").get<bool>()};
    for (const json& test : in.at("list")) {
        out.list.push_back({test.at("name").get<std::string>(), test.value("problem", "")});
    }
    return out;
}

LiveFlow readFlow(const json& in, std::optional<LiveFlow> out) {
    const auto version = in.at("version").get<unsigned>();
    if (!out || out->version != version) {
        out = LiveFlow{.name = in.at("name").get<std::string>(), .version = version};
    }
    for (const json& step : in.at("steps")) {
        out->steps[step.at(0).get<std::size_t>()] = step.at(1).get<unsigned>();
    }
    for (const json& value : in.at("values")) {
        out->values[{value.at(0).get<std::size_t>(), value.at(1).get<std::size_t>()}] =
            value.at(2).get<std::string>();
    }
    out->paused.reset();
    if (in.contains("paused")) {
        out->paused = in.at("paused").get<std::size_t>();
    }
    return *std::move(out);
}

SuiteReport readSuite(const json& in) {
    static const std::map<std::string, TestState> kStates{{"running", TestState::Running},
                                                          {"passed", TestState::Passed},
                                                          {"failed", TestState::Failed}};
    return {.suite = in.at("suite").get<unsigned>(),
            .test = in.at("test").get<std::size_t>(),
            .state = kStates.at(in.at("state").get<std::string>()),
            .problem = in.value("problem", ""),
            .said = in.at("said").get<std::string>(),
            .photos = in.value("photos", std::vector<std::string>()),
            .seconds = in.value("seconds", 0.0)};
}

LiveProfile readProfile(const json& in) {
    const auto costs = [&](std::string_view list) {
        std::vector<LiveCost> out;
        for (const json& cost : in.at(list)) {
            out.push_back({.name = cost.at("name").get<std::string>(),
                           .seconds = cost.at("seconds").get<double>(),
                           .slowest = cost.at("slowest").get<double>(),
                           .calls = cost.at("calls").get<unsigned>()});
        }
        return out;
    };
    return {.frames = in.at("frames").get<unsigned>(),
            .seconds = in.at("seconds").get<double>(),
            .slowest = in.at("slowest").get<double>(),
            .parts = costs("parts"),
            .actors = costs("actors"),
            .scripts = costs("scripts")};
}

Look takeLook(std::string_view& bytes) {
    const auto record = take<LookRecord>(bytes);
    return {record.actor, record.frame, readModel(record, bytes)};
}

}  // namespace stagekit::link
