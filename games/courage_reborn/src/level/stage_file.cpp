#include "courage/level/stage_file.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>

#include "courage/level/land_file.hpp"
#include "courage/level/light_json.hpp"
#include "courage/level/saved_object.hpp"
#include "courage/stage/stage.hpp"
#include "game/links.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_numbers.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit::level {
namespace {

using nlohmann::json;
namespace fs = std::filesystem;

constexpr std::string_view kSettings = "models.json";
constexpr std::string_view kAdded = "added_models.json";
constexpr const char* kLight = "light";
constexpr const char* kLamps = "lamps";
constexpr const char* kSaveSlot = "saveSlot";
constexpr const char* kInRoom = "inRoom";

json readSettings(const fs::path& folder) { return parseJson(readText(folder / kSettings)); }

void writeSettings(const fs::path& folder, const json& settings) {
    replaceText(folder / kSettings, settings.dump(2) + "\n");
}

unsigned freeSaveSlot(const fs::path& folder) {
    std::set<unsigned> used;
    for (const std::string& stage : customStages(folder.parent_path())) {
        used.insert(saveSlot(folder.parent_path() / stage));
    }
    const auto free =
        std::ranges::find_if(kFreeSaveSlots, [&](unsigned slot) { return !used.contains(slot); });
    if (free == kFreeSaveSlots.end()) {
        fail(
            "the game can keep chests and switches for {} new stages, and this project already "
            "has that many. Delete one you do not need",
            kFreeSaveSlots.size());
    }
    return *free;
}

Object readOwnModel(const fs::path& folder, const json& in) {
    Object out = readModel(in);
    out.file = kRoomFile;
    if (fs::path(out.model).extension() == kLandExtension) {
        out.land = std::make_shared<const Land>(readLand(safePath(folder, out.model)));
    }
    return out;
}

void writeLandOf(const fs::path& folder, const Object& object) {
    if (object.land) {
        const fs::path file = safePath(folder, object.model);
        courage::requireNoLinkTo(folder, file);
        writeLand(file, *object.land);
    }
}

}  // namespace

bool isCustomStage(const fs::path& folder) { return fs::is_regular_file(folder / kSettings); }

std::vector<std::string> customStages(const fs::path& projects) {
    std::vector<std::string> out;
    if (!fs::is_directory(projects)) {
        return out;
    }
    for (const auto& entry : fs::directory_iterator(projects)) {
        if (isCustomStage(entry.path())) {
            out.push_back(entry.path().filename().string());
        }
    }
    std::ranges::sort(out);
    return out;
}

void createStage(const fs::path& folder, const fs::path& paints, const StageLight& light) {
    if (fs::exists(folder)) {
        fail("{} already exists", folder.string());
    }
    const std::string name = folder.filename().string();
    (void)Stage(name, name);
    const unsigned slot = freeSaveSlot(folder);
    fs::create_directories(folder / "models");
    fs::copy_file(paints, folder / kPaintsFile);
    writeSettings(folder, {{"title", name}, {kSaveSlot, slot}});
    Object land = newLand();
    land.model = freeLandFile({}, {});
    writeOwnObjects(folder, {land, newLight(light)});
}

std::string stageTitle(const fs::path& folder) {
    return readSettings(folder).value("title", folder.filename().string());
}

unsigned saveSlot(const fs::path& folder) {
    return readSettings(folder).value(kSaveSlot, StageSettings{}.saveSlot);
}

std::vector<Object> readOwnObjects(const fs::path& folder) {
    const json settings = readSettings(folder);
    std::vector<Object> out;
    for (const json& model : settings.at("models")) {
        out.push_back(readOwnModel(folder, model));
    }
    for (const json& lamp : settings.value(kLamps, json::array())) {
        out.push_back(readLampObject(lamp));
        out.back().file = kRoomFile;
    }
    if (settings.contains(kLight)) {
        out.push_back(newLight(readLight(settings.at(kLight))));
    }
    return out;
}

void writeOwnObjects(const fs::path& folder, const std::vector<Object>& objects) {
    json settings = readSettings(folder);
    json list = json::array();
    json lamps = json::array();
    settings.erase(kLight);
    for (const Object& object : objects) {
        if (object.light) {
            settings[kLight] = lightToJson(*object.light);
            continue;
        }
        if (object.lamp) {
            lamps.push_back(lampObjectToJson(object));
            continue;
        }
        writeLandOf(folder, object);
        list.push_back(modelToJson(object));
    }
    settings["models"] = std::move(list);
    settings[kLamps] = std::move(lamps);
    writeSettings(folder, settings);
}

std::vector<Object> readModels(const fs::path& folder) {
    if (isCustomStage(folder)) {
        return readOwnObjects(folder);
    }
    std::vector<Object> out;
    if (fs::exists(folder / kAdded)) {
        for (const json& in : parseJson(readText(folder / kAdded))) {
            out.push_back(readOwnModel(folder, in));
        }
    }
    return out;
}

std::vector<Object> readCreatures(const fs::path& folder) {
    std::vector<Object> out = readModels(folder);
    std::erase_if(out, [](const Object& object) { return !object.isCreature(); });
    return out;
}

std::vector<Object> readAddedModels(const fs::path& folder, const Scene& scene) {
    std::vector<Object> out;
    if (!fs::exists(folder / kAdded)) {
        return out;
    }
    for (const json& in : parseJson(readText(folder / kAdded))) {
        const auto room = checkedNumber<unsigned>(in.at(kInRoom));
        const auto file = std::ranges::find(scene.files(), std::optional(room), &LayoutFile::room);
        if (file == scene.files().end()) {
            fail("a model was added to room {}, which this stage does not have", room);
        }
        Object& model = out.emplace_back(readOwnModel(folder, in));
        model.file = static_cast<std::size_t>(file - scene.files().begin());
    }
    return out;
}

void writeAddedModels(const fs::path& folder, const std::vector<Object>& objects,
                      const Scene& scene) {
    if (objects.empty()) {
        fs::remove(folder / kAdded);
        return;
    }
    json list = json::array();
    for (const Object& object : objects) {
        writeLandOf(folder, object);
        list.push_back(modelToJson(object));
        list.back()[kInRoom] = scene.files().at(object.file).room.value_or(0);
    }
    replaceText(folder / kAdded, list.dump(2) + "\n");
}

}  // namespace stagekit::level
