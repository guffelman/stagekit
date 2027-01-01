#include "courage/level/mod_builder.hpp"

#include <algorithm>
#include <optional>
#include <set>
#include <utility>

#include "courage/level/creature_files.hpp"
#include "courage/level/custom_stage.hpp"
#include "courage/level/project.hpp"
#include "courage/level/stage_edits.hpp"
#include "courage/level/stage_file.hpp"
#include "game/links.hpp"
#include "stagekit/project/scripts.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::level {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kBuilt = "built";
constexpr std::string_view kDraft = "built.new";

std::optional<fs::path> builtFolder(const fs::path& stage) {
    if (fs::is_directory(stage / kBuilt)) {
        return stage / kBuilt;
    }
    if (fs::is_directory(stage / kModFolder)) {
        return stage / kModFolder / kModOverrides;
    }
    return std::nullopt;
}

std::map<std::string, Bytes> readBuilt(const fs::path& stage) {
    const auto folder = builtFolder(stage);
    if (!folder) {
        fail("open {} and save it once more, its files for the mod are missing",
             stage.filename().string());
    }
    std::map<std::string, Bytes> out;
    if (!fs::is_directory(*folder)) {
        return out;
    }
    for (const auto& entry : fs::recursive_directory_iterator(*folder)) {
        if (entry.is_regular_file() && !entry.path().filename().string().starts_with("._")) {
            out[entry.path().lexically_relative(*folder).generic_string()] = readFile(entry.path());
        }
    }
    return out;
}

std::map<std::string, std::string> usedScripts(const fs::path& stage, const Extensions& extensions,
                                               const std::vector<ScriptPlace>& placed) {
    std::set<std::string> names;
    std::ranges::transform(placed, std::inserter(names, names.end()), &ScriptPlace::script);
    if (fs::is_regular_file(scriptFile(stage, kStageScript))) {
        names.emplace(kStageScript);
    }
    std::map<std::string, std::string> out;
    for (const std::string& name : names) {
        const fs::path file = extensions.script(stage, name);
        if (!fs::is_regular_file(file)) {
            fail("the script {} is missing", file.string());
        }
        out[name] = readText(file);
    }
    return out;
}

void useLight(StageMod& out, const fs::path& folder) {
    const std::vector<Object> objects = readOwnObjects(folder);
    const auto light = std::ranges::find_if(objects, &Object::isLight);
    if (light != objects.end()) {
        out.look = light->light->screen;
        out.music = light->light->music;
        out.lampShare = light->light->live().lamps;
    }
}

StageMod readStage(const fs::path& folder, const Extensions& extensions) {
    courage::requireInside(folder.parent_path(), folder);
    StageMod out;
    out.stage = folder.filename().string();
    out.isNew = isCustomStage(folder);
    out.title = out.isNew ? stageTitle(folder) : out.stage;
    out.overrides = readBuilt(folder);
    if (out.isNew) {
        useLight(out, folder);
    }
    out.creatures = placedCreatures(folder, readCreatures(folder));
    placeScripts(out, folder, extensions, readScriptPlaces(folder / kStageEditsFile));
    return out;
}

void refuseClashes(const std::vector<StageMod>& stages) {
    std::map<std::string_view, const StageMod*> owners;
    for (const StageMod& stage : stages) {
        for (const auto& [path, data] : stage.overrides) {
            const StageMod& owner = *owners.try_emplace(path, &stage).first->second;
            if (owner.overrides.at(path) != data) {
                fail(
                    "{} and {} both change {}, and a mod can only hold one of them. Restore it in "
                    "one of the two stages",
                    owner.stage, stage.stage, path);
            }
        }
    }
}

void refuseSharedSlots(const std::vector<StageMod>& stages, const Project& project) {
    std::map<unsigned, std::string_view> owners;
    for (const StageMod& stage : stages) {
        if (!stage.isNew) {
            continue;
        }
        const unsigned slot = saveSlot(project.folder(stage.stage));
        const auto [owner, isFree] = owners.try_emplace(slot, stage.stage);
        if (!isFree) {
            fail(
                "{} and {} both use save slot {}, so a chest opened in one is open in the other. "
                "Leave one of the two out of the mod",
                owner->second, stage.stage, slot);
        }
    }
}

}  // namespace

std::vector<std::string> exportedStages(const fs::path& root) {
    std::vector<std::string> out;
    if (!fs::is_directory(root)) {
        return out;
    }
    for (const auto& entry : fs::directory_iterator(root)) {
        if (fs::is_regular_file(entry.path() / kStageEditsFile) && builtFolder(entry.path())) {
            out.push_back(entry.path().filename().string());
        }
    }
    std::ranges::sort(out);
    return out;
}

bool isBuilt(const fs::path& stage) {
    const auto folder = builtFolder(stage);
    if (!folder || !fs::is_directory(*folder)) {
        return folder.has_value();
    }
    FileTimes sources = modelTimes(stage, readModels(stage));
    for (const auto& entry : fs::directory_iterator(stage)) {
        if (entry.path().extension() == ".json") {
            sources[entry.path()] = entry.last_write_time();
        }
    }
    const FileTime built = fs::last_write_time(*folder);
    return std::ranges::none_of(sources, [&](const auto& source) { return source.second > built; });
}

void writeBuilt(const fs::path& stage, const std::map<std::string, Bytes>& files) {
    courage::requireNoLinkTo(stage.parent_path(), stage);
    const fs::path draft = stage / kDraft;
    fs::remove_all(draft);
    fs::create_directories(draft);
    for (const auto& [path, data] : files) {
        writeFile(safePath(draft, path), data);
    }
    fs::remove_all(stage / kBuilt);
    fs::rename(draft, stage / kBuilt);
}

void placeScripts(StageMod& stage, const fs::path& folder, const Extensions& extensions,
                  std::vector<ScriptPlace> placed) {
    stage.scripts = usedScripts(folder, extensions, placed);
    stage.placed = std::move(placed);
}

Mod readMod(const Project& project, const Extensions& extensions) {
    Mod out;
    out.info = project.info().mod;
    out.info.description = "Made in stageforge";
    for (const std::string& stage : project.info().stages) {
        if (!fs::is_directory(project.folder(stage))) {
            fail("the folder of {} is gone, open the stage and leave it out of the mod", stage);
        }
        out.stages.push_back(readStage(project.folder(stage), extensions));
    }
    for (const fs::path& scripts : {project.root() / "scripts", project.root() / kItemUses}) {
        courage::requireInside(project.root(), scripts);
    }
    out.actorScripts = readScripts(project.root());
    out.itemUses = readScripts(project.root() / kItemUses);
    refuseClashes(out.stages);
    refuseSharedSlots(out.stages, project);
    return out;
}

}  // namespace stagekit::level
