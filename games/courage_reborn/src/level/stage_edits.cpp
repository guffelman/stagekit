#include "courage/level/stage_edits.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <utility>

#include "courage/level/exits.hpp"
#include "courage/level/game_stage.hpp"
#include "courage/level/layout_patch.hpp"
#include "courage/level/saved_object.hpp"
#include "stagekit/project/scripts.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_numbers.hpp"
#include "stagekit/utility/json_text.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit::level {
namespace {

using nlohmann::json;

constexpr int kVersion = 2;
constexpr const char* kCreatures = "creatures";
constexpr const char* kFile = "file";

json linksToJson(const std::vector<ScriptLink>& links, const Scene& scene) {
    json out = json::array();
    for (const auto& [name, method, id] : links) {
        if (const Object* target = scene.find(id)) {
            const auto& [x, y, z] = target->position;
            json& link = out.emplace_back(json{{"name", name},
                                               {"method", method},
                                               {"actor", target->name},
                                               {"position", {x, y, z}}});
            if (!target->isCreature()) {
                link[kFile] = scene.files()[target->file].archive;
            }
        }
    }
    return out;
}

void saveLinks(const Object& object, const Scene& scene, json& out) {
    if (!object.scriptLinks.empty()) {
        out["scriptLinks"] = linksToJson(object.scriptLinks, scene);
    }
}

json creatureToJson(const Object& object, const Scene& scene) {
    json out = modelToJson(object);
    saveLinks(object, scene, out);
    return out;
}

json toJson(const Object& object, const Scene& scene) {
    json out = actorToJson(object);
    out["file"] = scene.files()[object.file].archive;
    saveLinks(object, scene, out);
    if (object.slot) {
        out["slot"] = *object.slot;
    }
    return out;
}

Object readObject(const json& in, const Scene& scene) {
    Object out = readActor(in);
    const auto archive = in.at("file").get<std::string>();
    const auto file = std::ranges::find(scene.files(), archive, &LayoutFile::archive);
    if (file == scene.files().end()) {
        fail("the project changes {}, which this stage does not have", archive);
    }
    out.file = static_cast<std::size_t>(file - scene.files().begin());
    if (in.contains("slot")) {
        out.slot = checkedNumber<std::uint32_t>(in.at("slot"));
    }
    if (!out.exit) {
        readDestination(out, scene);
    }
    return out;
}

const Object& findOriginal(const Scene& scene, const Object& object) {
    for (const auto& [id, original] : scene.objects()) {
        if (original.file == object.file && original.tag == object.tag &&
            original.slot == object.slot) {
            return original;
        }
    }
    fail("the project changes {} in {}, which this stage does not have", object.name, object.tag);
}

const Object* findCreature(const Scene& scene, const json& in) {
    const auto name = in.at("name").get<std::string>();
    const Vec3 position = readVec3(in.at("position"));
    for (const auto& [id, object] : scene.objects()) {
        if (object.isCreature() && object.name == name && object.position == position) {
            return &object;
        }
    }
    return nullptr;
}

ObjectId findTarget(const json& link, const Change& change, const Scene& scene) {
    const auto name = link.at("actor").get<std::string>();
    const Vec3 position = readVec3(link.at("position"));
    const auto archive = link.value(kFile, std::string());
    const auto isTarget = [&](const Object& object) {
        return object.takesScript() && object.name == name && object.position == position &&
               (archive.empty() || scene.files()[object.file].archive == archive);
    };
    if (const auto found = std::ranges::find_if(change.after, isTarget);
        found != change.after.end()) {
        return found->id;
    }
    for (const auto& [id, object] : scene.objects()) {
        if (isTarget(object) &&
            std::ranges::find(change.before, id, &Object::id) == change.before.end()) {
            return id;
        }
    }
    fail("the project links to {}, which this stage does not have", name);
}

std::vector<ScriptLink> readLinks(const json& in, const Change& change, const Scene& scene) {
    std::vector<ScriptLink> out;
    for (const json& link : in.value("scriptLinks", json::array())) {
        out.push_back({link.at("name").get<std::string>(), link.at("method").get<std::string>(),
                       findTarget(link, change, scene)});
    }
    return out;
}

std::vector<PlaceLink> readPlaceLinks(const json& in) {
    std::vector<PlaceLink> out;
    for (const json& link : in.value("scriptLinks", json::array())) {
        PlaceLink& read = out.emplace_back();
        read.name = link.at("name").get<std::string>();
        read.method = link.at("method").get<std::string>();
        read.target = readVec3(link.at("position"));
        if (const auto file = link.value(kFile, std::string()); !file.empty()) {
            read.actor = link.at("actor").get<std::string>();
            read.room = roomOf(file);
        }
    }
    return out;
}

json toJson(const Swaps& swaps) {
    json out = json::array();
    for (const auto& [clip, swap] : swaps) {
        json& item = out.emplace_back(json{{"archive", clip.archive},
                                           {"file", clip.file},
                                           {"modelArchive", swap.model.archive},
                                           {"model", swap.model.file},
                                           {"source", swap.source}});
        if (!swap.motion.empty()) {
            item["motion"] = swap.motion;
        }
    }
    return out;
}

Swaps readSwaps(const json& in) {
    Swaps out;
    for (const json& item : in) {
        const auto text = [&](const char* key) { return item.at(key).get<std::string>(); };
        Swap& swap = out[{text("archive"), text("file")}];
        swap.model = {text("modelArchive"), text("model")};
        swap.source = localPath(text("source"));
        swap.motion = item.value("motion", "");
    }
    return out;
}

json readChanges(const std::filesystem::path& file) {
    json out = parseJson(readText(file));
    if (out.at("version") != kVersion) {
        fail("{} was saved by another version of stageforge", file.string());
    }
    return out;
}

}  // namespace

void writeStageEdits(const Scene& original, const Scene& scene, const Swaps& swaps,
                     const std::filesystem::path& file) {
    json changed = json::array();
    json added = json::array();
    json removed = json::array();
    json creatures = json::array();
    for (const auto& [id, object] : scene.objects()) {
        if (object.isCreature() && !object.script.empty()) {
            creatures.push_back(creatureToJson(object, scene));
        }
        if (object.isOwn()) {
            continue;
        }
        const Object* before = original.find(id);
        if (before == nullptr) {
            added.push_back(toJson(object, scene));
        } else if (*before != object) {
            changed.push_back(toJson(object, scene));
        }
    }
    for (const auto& [id, object] : original.objects()) {
        if (!object.isOwn() && scene.find(id) == nullptr) {
            removed.push_back(toJson(object, original));
        }
    }
    json out{{"version", kVersion}, {"stage", scene.stage()}, {"changed", changed},
             {"added", added},      {"removed", removed},     {"animations", toJson(swaps)}};
    if (!creatures.empty()) {
        out[kCreatures] = std::move(creatures);
    }
    replaceText(file, out.dump(2) + "\n");
}

StageEdits readStageEdits(Scene& scene, const std::filesystem::path& file) {
    const json in = readChanges(file);
    StageEdits edits;
    edits.swaps = readSwaps(in.at("animations"));
    Change& out = edits.change;
    for (const json& item : in.at("changed")) {
        Object object = readObject(item, scene);
        const Object& before = findOriginal(scene, object);
        object.id = before.id;
        object.path = before.path;
        out.before.push_back(before);
        out.after.push_back(std::move(object));
    }
    for (const json& item : in.at("removed")) {
        out.before.push_back(findOriginal(scene, readObject(item, scene)));
    }
    for (const json& item : in.at("added")) {
        Object object = readObject(item, scene);
        if (object.isExitRow()) {
            fail("the project adds an exit with no box or door");
        }
        if (object.isPathPoint()) {
            fail("the project adds a path point, which is not possible yet");
        }
        object.id = scene.nextId();
        object.slot.reset();
        out.after.push_back(std::move(object));
    }
    json creatures = json::array();
    for (const json& item : in.value(kCreatures, json::array())) {
        if (const Object* creature = findCreature(scene, item)) {
            creatures.push_back(item);
            out.before.push_back(*creature);
            out.after.push_back(*creature);
        }
    }
    auto linked = out.after.begin();
    for (const json* list : {&in.at("changed"), &in.at("added"), &std::as_const(creatures)}) {
        for (const json& item : *list) {
            linked->scriptLinks = readLinks(item, out, scene);
            ++linked;
        }
    }
    return edits;
}

std::vector<ScriptPlace> readScriptPlaces(const std::filesystem::path& file) {
    const json in = readChanges(file);
    std::vector<ScriptPlace> out;
    const json creatures = in.value(kCreatures, json::array());
    for (const json* list : {&in.at("changed"), &in.at("added"), &creatures}) {
        for (const json& item : *list) {
            if (item.contains("script")) {
                ScriptPlace& place = out.emplace_back();
                place.script = item.at("script").get<std::string>();
                place.position = readVec3(item.at("position"));
                place.values = readScriptValues(item);
                place.links = readPlaceLinks(item);
                const auto archive = item.value(kFile, std::string());
                if (list != &creatures && !archive.empty()) {
                    place.actor = item.value("name", std::string());
                    place.room = roomOf(archive);
                }
            }
        }
    }
    sortPlaces(out);
    return out;
}

Scene withChanges(Scene scene, const std::filesystem::path& folder) {
    if (std::filesystem::exists(folder / kStageEditsFile)) {
        const StageEdits edits = readStageEdits(scene, folder / kStageEditsFile);
        scene.replace(edits.change.before, edits.change.after);
    }
    return scene;
}

std::map<std::string, Bytes> exportLayouts(const Scene& scene) {
    std::map<std::string, Bytes> out;
    for (std::size_t index = 0; index < scene.files().size(); ++index) {
        const LayoutFile& file = scene.files()[index];
        Bytes data = patchLayout(scene, index);
        if (data != file.original) {
            out[file.archive.substr(1) + "/" + file.member] = std::move(data);
        }
    }
    return out;
}

}  // namespace stagekit::level
