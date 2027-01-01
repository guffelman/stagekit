#include "mod/mod_files.hpp"

#include <format>
#include <nlohmann/json.hpp>
#include <ranges>

#include "courage/embedded.hpp"
#include "courage/mod/actor_list.hpp"
#include "courage/mod/creatures.hpp"
#include "courage/mod/mod_items.hpp"
#include "courage/mod/mod_menu.hpp"
#include "courage/mod/mod_missions.hpp"
#include "courage/mod/player_files.hpp"
#include "courage/stage/flames.hpp"
#include "courage/stage/lamp.hpp"
#include "courage/stage/mod.hpp"
#include "game/links.hpp"
#include "mod/main_script.hpp"
#include "mod/mod_contents.hpp"
#include "mod/mod_creatures.hpp"
#include "mod/mod_lamps.hpp"
#include "mod/mod_probes.hpp"
#include "mod/mod_screens.hpp"
#include "mod/other_mods.hpp"
#include "mod/shared_textures.hpp"
#include "stagekit/framework/script_modules.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"
#include "stagekit/utility/text.hpp"

namespace stagekit::courage {
namespace {

using nlohmann::json;
namespace fs = std::filesystem;

void writeFiles(const std::map<std::string, Bytes>& files, const fs::path& folder) {
    for (const auto& [path, data] : files) {
        writeFile(safePath(folder, path), data);
    }
}

std::string modulesFolder(const Mod& mod) {
    return std::format("scripts.{}.{}", scriptsVersion(mod), kModules);
}

void writeScripts(const Mod& mod, const std::map<std::string, std::string>& scripts,
                  const fs::path& root, std::string_view folder) {
    const std::string version = scriptsVersion(mod);
    const std::string modules = std::format("scripts.{}.{}", version, kModules);
    for (const auto& [name, text] : scripts) {
        writeText(safePath(root / "scripts" / version / folder, name + ".luau"),
                  withModulesFrom(text, modules));
    }
}

void writeModule(const Mod& mod, const fs::path& folder, std::string_view name,
                 std::string_view text) {
    const std::string version = scriptsVersion(mod);
    std::string script(text);
    replaceAll(script, "@modules@", "scripts." + version);
    writeText(folder / "scripts" / version / std::format("{}.luau", name), script);
}

void writeLibraries(const Mod& mod, const fs::path& folder) {
    const fs::path list = folder / "assets/libraries.json";
    if (fs::exists(list)) {
        for (const auto& name : parseJson(readText(list)).get<std::vector<std::string>>()) {
            const fs::path file = safePath(folder, name);
            requireNoLinkTo(folder, file);
            fs::remove(file);
            for (fs::path parent = file.parent_path();
                 parent != folder && fs::is_directory(parent) && fs::is_empty(parent);
                 parent = parent.parent_path()) {
                fs::remove(parent);
            }
        }
        fs::remove(list);
    }
    if (!mod.libraries.empty()) {
        for (const std::string& name : std::views::keys(mod.libraries)) {
            requireNoLinkTo(folder, safePath(folder, name));
        }
        writeFiles(mod.libraries, folder);
        const auto names = std::views::keys(mod.libraries);
        writeText(list, json(std::vector<std::string>(names.begin(), names.end())).dump());
    }
}

void writeItems(const Mod& mod, const fs::path& folder) {
    const fs::path items = folder / "assets/items.json";
    fs::remove(items);
    fs::remove_all(folder / "assets/items");
    if (mod.items.empty()) {
        return;
    }
    checkItems(mod.items);
    writeText(items, gameItems(mod.items));
    writeFiles(mod.itemPictures, folder / "assets");
    writeModule(mod, folder, kItemsModule, embedded::kModItems);
    writeModule(mod, folder, kUsesModule, embedded::kModItemUses);
    writeModule(mod, folder, "item_use", embedded::kItemUse);
    writeModule(mod, folder, "link_motions", embedded::kLinkMotions);
    writeScripts(mod, usesOf(mod.items, mod.itemUses), folder, kItemUses);
}

void writeEffects(const Mod& mod, const fs::path& folder) {
    const fs::path effects = folder / "assets/effects.json";
    fs::remove(effects);
    if (!mod.effects.empty()) {
        writeText(effects, mod.effects);
        writeModule(mod, folder, kEffectsModule, embedded::kModEffects);
    }
}

void writeLamps(const Mod& mod, const std::string& lamps, const fs::path& folder) {
    const fs::path list = folder / "assets/lamps.json";
    fs::remove(list);
    if (lamps.empty()) {
        return;
    }
    writeText(list, lamps);
    std::string script(embedded::kModLamps);
    replaceAll(script, "@slots@", std::to_string(kMostLamps));
    replaceAll(script, "@fade@", std::format("{}", kLampFade));
    replaceAll(script, "@brightest@", std::format("{}", kBrightest));
    replaceAll(script, "@flameVertex@", embedded::kFlameVertex);
    replaceAll(script, "@flamePixel@", embedded::kFlamePixel);
    replaceAll(script, "@unit@", std::format("{:.1f}", kFlameUnit));
    replaceAll(script, "@halo@", std::format("{:.1f}", kFlameHalo));
    writeModule(mod, folder, kLampsModule, script);
}

void writeProbes(const Mod& mod, const std::string& probes, const fs::path& folder) {
    const fs::path list = folder / "assets/light_probes.json";
    fs::remove(list);
    if (!probes.empty()) {
        writeText(list, probes);
        writeModule(mod, folder, kProbesModule, embedded::kModProbes);
    }
}

void writeScreens(const Mod& mod, const std::string& screens, const fs::path& folder) {
    const fs::path list = folder / "assets/screens.json";
    fs::remove(list);
    if (!screens.empty()) {
        writeText(list, screens);
        writeModule(mod, folder, kScreensModule, embedded::kModScreens);
    }
}

void writeMusic(const Mod& mod, const fs::path& folder) {
    const fs::path list = folder / "assets/music.json";
    fs::remove(list);
    if (const auto places = musicPlaces(mod); !places.empty()) {
        writeText(list, json(places).dump());
        writeModule(mod, folder, kMusicModule, embedded::kModMusic);
    }
}

void writeCreatures(const Mod& mod, const std::string& creatures, const fs::path& folder) {
    const fs::path list = folder / "assets/creatures.json";
    fs::remove(list);
    if (!creatures.empty()) {
        writeText(list, creatures);
        writeModule(mod, folder, kCreaturesModule, embedded::kModCreatures);
    }
}

void writeRigs(const Mod& mod, const fs::path& folder) {
    const fs::path list = folder / "assets/rigs.json";
    fs::remove(list);
    if (!mod.rigs.empty()) {
        json rigs;
        for (const auto& [name, archive] : mod.rigs) {
            rigs[name] = {{"archive", archive},
                          {"version", creatureVersion(mod.overrides, archive)}};
        }
        writeText(list, rigs.dump());
    }
}

void writeCast(const Mod& mod, const fs::path& folder) {
    const fs::path cast = folder / "assets/cast.json";
    fs::remove(cast);
    if (!mod.cast.empty()) {
        writeText(cast, mod.cast);
        std::string script(embedded::kModCast);
        replaceAll(script, "@cues@", withModulesFrom(cueList(mod.cues), modulesFolder(mod)));
        writeModule(mod, folder, kCastModule, script);
    }
}

void writeSoundEffects(const Mod& mod, const fs::path& folder) {
    const fs::path list = folder / "assets/sounds.json";
    fs::remove(list);
    fs::remove_all(folder / "assets" / kSoundEffects);
    if (!playsSounds(mod)) {
        return;
    }
    const json files = soundFiles(mod);
    writeText(list, files.dump());
    for (const auto& [number, data] : mod.gameSounds) {
        writeFile(folder / "assets" / files["game"][std::to_string(number)], data);
    }
    for (const auto& [name, data] : mod.ownSounds) {
        writeFile(safePath(folder / "assets", files["own"][name]), data);
    }
    writeModule(mod, folder, kSoundsModule, embedded::kModSounds);
}

void writeMissions(const Mod& mod, const fs::path& folder) {
    const fs::path missions = folder / "assets/missions.json";
    fs::remove(missions);
    if (mod.missions.empty()) {
        return;
    }
    checkMissions(mod.missions);
    writeText(missions, gameMissions(mod.missions));
    writeModule(mod, folder, kMissionsModule, embedded::kModMissions);
}

void writePopup(const Mod& mod, bool needed, const fs::path& folder) {
    const fs::path page = folder / "creact/popup.bundle.js";
    fs::remove(page);
    if (needed) {
        std::string script(embedded::kPopupPage);
        replaceAll(script, "@mod@", jsonText(mod.info.id));
        writeText(page, script);
    }
}

void writeMenu(const Mod& mod, const fs::path& folder) {
    const std::string shown = menuOf(mod);
    const fs::path page = folder / "creact/panel.bundle.js";
    const fs::path menu = folder / "assets/menu.json";
    const fs::path settings = folder / "assets/settings.json";
    if (fs::exists(menu)) {
        for (const fs::path& file : {page, menu, settings}) {
            fs::remove(file);
        }
    }
    if (shown.empty()) {
        return;
    }
    checkMenu(shown);
    std::string script(embedded::kMenuPage);
    replaceAll(script, "@mod@", jsonText(mod.info.id));
    replaceAll(script, "@title@", jsonText(json::parse(shown).at("title").get<std::string>()));
    writeText(page, script);
    writeText(menu, shown);
    writeModule(mod, folder, kMenuModule, embedded::kModMenu);
    if (const std::string schema = menuSettings(shown); !schema.empty()) {
        writeText(settings, schema);
    }
}

bool isOurs(const fs::path& folder, const std::string& id) {
    if (!fs::exists(folder)) {
        return true;
    }
    const fs::path about = folder / "mod.json";
    if (!fs::exists(about)) {
        return false;
    }
    const json in = parseJson(readText(about), DamagedJson::IsDiscarded);
    return in.is_object() && in.value("id", json()) == id;
}

}  // namespace

void writeMod(const Mod& mod, const fs::path& folder) {
    requireOwnFiles(folder);
    if (!isOurs(folder, mod.info.id)) {
        fail("{} holds something other than this mod", folder.string());
    }
    replaceText(folder / "mod.json", modJson(mod.info));
    const fs::path overrides = folder / kModOverrides;
    const fs::path sounds = folder / "assets" / kSounds;
    fs::remove_all(overrides);
    fs::remove_all(sounds);
    fs::remove_all(folder / "scripts");
    writeFiles(mod.overrides, overrides);
    writeFiles(mod.sounds, sounds);
    writeLibraries(mod, folder);
    writeScripts(mod, mod.modules, folder, kModules);
    writeScripts(mod, mod.actorScripts, folder, kActorScripts);
    writeScripts(mod, systemScripts(mod), folder, kSystems);
    for (const StageMod& stage : mod.stages) {
        writeFiles(stage.overrides, overrides);
        writeScripts(mod, stage.scripts, folder, stage.stage);
    }
    const std::string lamps = manyLamps(mod);
    const std::string creatures = creaturesOf(mod);
    const std::string probes = lightProbes(mod);
    if (playsSounds(mod) || !mod.effects.empty() || !mod.cast.empty() || !lamps.empty() ||
        hasLargeRoom(mod) || !creatures.empty() || !mod.rigs.empty() || !probes.empty()) {
        writeActorList(folder);
    }
    if (hasActions(mod)) {
        writeModule(mod, folder, kActionsModule, embedded::kModActions);
    }
    writeItems(mod, folder);
    writeEffects(mod, folder);
    writeCast(mod, folder);
    writeCreatures(mod, creatures, folder);
    writeRigs(mod, folder);
    writeLamps(mod, lamps, folder);
    writeProbes(mod, probes, folder);
    const SharedTextures shared = sharedTextures(mod);
    if (!shared.module.empty()) {
        writeModule(mod, folder, shared.module, shared.script);
    }
    if (hasLargeRoom(mod)) {
        writeModule(mod, folder, kRoomsModule, embedded::kModRooms);
    }
    writeScreens(mod, screensOf(mod), folder);
    writeMusic(mod, folder);
    writeSoundEffects(mod, folder);
    writeMissions(mod, folder);
    writeMenu(mod, folder);
    writePopup(mod, hasScripts(mod) || !creatures.empty(), folder);
    if (changesPlayer(mod)) {
        writeText(folder / std::format("{}.luau", kPlayerSpaceModule), playerSpace());
    }
    const fs::path entry = folder / "main.luau";
    const std::string script = mainScript(mod, shared.module);
    if (!fs::exists(entry) || hasScripts(mod) || hasActions(mod) || !creatures.empty() ||
        readText(entry) != script) {
        writeText(entry, script);
    }
}

}  // namespace stagekit::courage
