#include "courage/level/saved_object.hpp"

#include <array>
#include <filesystem>
#include <format>

#include "courage/level/exit_json.hpp"
#include "courage/level/layout_patch.hpp"
#include "courage/level/light_json.hpp"
#include "courage/level/stage_light.hpp"
#include "stagekit/framework/option_json.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/json_numbers.hpp"
#include "stagekit/utility/names.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit::level {

using nlohmann::json;

namespace {

constexpr std::array<std::string_view, 4> kSideNames{"north", "east", "south", "west"};

json planToJson(const RoomPlan& plan) {
    json doorways = json::array();
    for (const auto& [side, center, floor, width, height] : plan.doorways) {
        doorways.push_back({{"side", kSideNames.at(static_cast<std::size_t>(side))},
                            {"center", center},
                            {"floor", floor},
                            {"width", width},
                            {"height", height}});
    }
    return {{"number", plan.number}, {"doorways", std::move(doorways)}};
}

void saveScript(const Object& object, json& out) {
    if (!object.script.empty()) {
        out["script"] = object.script;
    }
    for (const auto& [name, value] : object.scriptValues) {
        out["scriptValues"][name] = optionToJson(value);
    }
}

RoomPlan readPlan(const json& in) {
    RoomPlan out{checkedNumber<unsigned>(in.at("number")), {}};
    for (const json& doorway : in.at("doorways")) {
        out.doorways.push_back(
            {fromName<shapes::Side>(kSideNames, "side", doorway.at("side").get<std::string>()),
             doorway.at("center").get<float>(), doorway.at("floor").get<float>(),
             doorway.at("width").get<float>(), doorway.at("height").get<float>()});
    }
    return out;
}

}  // namespace

json actorToJson(const Object& object) {
    json out{{"list", object.tag},
             {"name", object.name},
             {"params", std::format("{:08X}", object.params)},
             {"position", {object.position.x, object.position.y, object.position.z}},
             {"angle", object.angle},
             {"setId", object.setId}};
    if (hasScale(object.tag)) {
        out["scale"] = {object.scale.x, object.scale.y, object.scale.z};
    }
    saveScript(object, out);
    if (object.exit) {
        out["exit"] = exitToJson(*object.exit);
    }
    return out;
}

Object readActor(const json& in) {
    Object out;
    out.tag = in.at("list").get<std::string>();
    if (recordSize(out.tag) == 0) {
        fail("the project has something in {}, which is not a list of the game", out.tag);
    }
    out.name = in.at("name").get<std::string>();
    out.params = readParams(in.at("params"));
    out.position = readVec3(in.at("position"));
    out.angle = readAngle(in.at("angle"));
    out.setId = checkedNumber<std::uint16_t>(in.at("setId"));
    if (in.contains("scale")) {
        out.scale = readVec3(in.at("scale"));
    }
    out.script = in.value("script", "");
    out.scriptValues = readScriptValues(in);
    if (in.contains("exit")) {
        out.exit = readExit(in.at("exit"));
    }
    return out;
}

json modelToJson(const Object& object) {
    json out{{"file", object.model},
             {"name", object.name},
             {"use", nameOf(object.use)},
             {"position", {object.position.x, object.position.y, object.position.z}},
             {"angle", object.angle},
             {"scale", {object.scale.x, object.scale.y, object.scale.z}}};
    if (object.plan) {
        out["room"] = planToJson(*object.plan);
    }
    if (object.flame != FlameLook{}) {
        out["flame"] = flameToJson(object.flame);
    }
    if (!object.loops.empty()) {
        out["loops"] = object.loops;
    }
    saveScript(object, out);
    return out;
}

Object readModel(const json& in) {
    const json& file = in.is_string() ? in : in.at("file");
    Object out;
    out.tag = kModelList;
    out.model = localPath(file.get<std::string>());
    out.name = std::filesystem::path(out.model).stem().string();
    if (in.is_object()) {
        out.name = in.value("name", out.name);
        out.position = readVec3(in.at("position"));
        out.angle = readAngle(in.at("angle"));
        out.scale = readVec3(in.at("scale"));
        out.use = readUse(in.value("use", nameOf(ModelUse::Solid)));
        if (in.contains("room")) {
            out.plan = readPlan(in.at("room"));
        }
        if (in.contains("flame")) {
            out.flame = readFlame(in.at("flame"));
        }
        out.loops = in.value("loops", out.loops);
        out.script = in.value("script", "");
        out.scriptValues = readScriptValues(in);
    }
    return out;
}

json lampObjectToJson(const Object& object) {
    json out = lampToJson(*object.lamp);
    out["name"] = object.name;
    out["position"] = {object.position.x, object.position.y, object.position.z};
    out["angle"] = object.angle;
    out["params"] = std::format("{:08X}", object.params);
    return out;
}

Object readLampObject(const json& in) {
    Object out = newLamp();
    out.lamp = readLamp(in);
    out.name = in.at("name").get<std::string>();
    out.position = readVec3(in.at("position"));
    out.angle = readAngle(in.at("angle"));
    out.params = readParams(in.at("params"));
    return out;
}

json savedObject(const Object& object) {
    if (object.lamp) {
        return lampObjectToJson(object);
    }
    return object.isModel() ? modelToJson(object) : actorToJson(object);
}

Object readSavedObject(const json& in) {
    if (in.contains("reach")) {
        return readLampObject(in);
    }
    return in.contains("list") ? readActor(in) : readModel(in);
}

ScriptValues readScriptValues(const json& in) {
    ScriptValues out;
    if (in.contains("scriptValues")) {
        for (const auto& [name, value] : in.at("scriptValues").items()) {
            out[name] = readOptionValue(value);
        }
    }
    return out;
}

}  // namespace stagekit::level
