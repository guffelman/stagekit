#include "framework/courage_reborn/mod_files.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <nlohmann/json.hpp>
#include <ranges>

#include "framework/courage_reborn/shader_code.hpp"
#include "framework/mod_creatures.hpp"
#include "framework/mod_lamps.hpp"
#include "framework/mod_probes.hpp"
#include "framework/mod_screens.hpp"
#include "stagekit/framework/mod_items.hpp"
#include "stagekit/framework/mod_menu.hpp"
#include "stagekit/framework/mod_missions.hpp"
#include "stagekit/framework/script_modules.hpp"
#include "stagekit/game/actor_list.hpp"
#include "stagekit/game/player_files.hpp"
#include "stagekit/stage/flames.hpp"
#include "stagekit/stage/lamp.hpp"
#include "stagekit/stage/mod.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "utility/embedded.hpp"
#include "utility/text.hpp"
#include "utility/xxhash64.hpp"

namespace stagekit::courage {
namespace {

using nlohmann::json;
namespace fs = std::filesystem;

constexpr std::string_view kActorScripts = "actors";
constexpr std::string_view kSystems = "systems";
constexpr std::string_view kModules = "modules";
constexpr std::string_view kSounds = "sounds";
constexpr std::string_view kSoundEffects = "sound_effects";
constexpr std::string_view kActionsModule = "actions";
constexpr std::string_view kCastModule = "cast";
constexpr std::string_view kCreaturesModule = "creatures";
constexpr std::string_view kEffectsModule = "effects";
constexpr std::string_view kItemsModule = "items";
constexpr std::string_view kItemUses = "uses";
constexpr std::string_view kUsesModule = "item_uses";
constexpr std::string_view kLampsModule = "lamps";
constexpr std::string_view kProbesModule = "probes";
constexpr std::string_view kRoomsModule = "rooms";
constexpr std::string_view kScreensModule = "screens";
constexpr std::string_view kMusicModule = "music";
constexpr std::string_view kMenuModule = "menu";
constexpr std::string_view kMissionsModule = "missions";
constexpr std::string_view kSoundsModule = "sound_effects";

std::string menuOf(const Mod& mod) {
    if (!mod.menu.empty() || mod.missions.empty()) {
        return mod.menu;
    }
    return json{{"title", mod.info.name},
                {"pieces", {{{"kind", "missions"}, {"text", "Missions"}}}}}
        .dump();
}

json soundFiles(const Mod& mod) {
    json files{{"game", json::object()}, {"own", json::object()}};
    for (const std::uint32_t number : std::views::keys(mod.gameSounds)) {
        files["game"][std::to_string(number)] = std::format("{}/{}.wav", kSoundEffects, number);
    }
    for (const std::string& name : std::views::keys(mod.ownSounds)) {
        files["own"][name] = std::format("{}/own/{}.wav", kSoundEffects, name);
    }
    return files;
}

std::map<std::string, std::string> musicPlaces(const Mod& mod) {
    std::map<std::string, std::string> out;
    for (const StageMod& stage : mod.stages) {
        if (!stage.music.empty()) {
            out[stage.stage] = stage.music;
        }
    }
    return out;
}

std::map<std::string, std::string> systemScripts(const Mod& mod) {
    std::map<std::string, std::string> out;
    for (const auto& [name, system] : mod.systems) {
        out[name] = system.script;
    }
    return out;
}

std::string scriptsVersion(const Mod& mod) {
    std::string all = mod.info.id + mod.menu + mod.items + mod.missions + mod.effects + mod.cast +
                      soundFiles(mod).dump();
    const auto addAll = [&](const std::map<std::string, std::string>& scripts) {
        for (const auto& [name, text] : scripts) {
            all += std::format("{}\n{}\n", name, text);
        }
    };
    addAll(mod.modules);
    addAll(mod.actorScripts);
    addAll(mod.itemUses);
    addAll(systemScripts(mod));
    for (const StageMod& stage : mod.stages) {
        all += stage.stage;
        addAll(stage.scripts);
    }
    return std::format("v{:016x}", xxHash64(Bytes(all.begin(), all.end())));
}

std::string requireAll(const std::map<std::string, std::string>& scripts, std::string_view folder,
                       std::string_view indent) {
    std::string out;
    for (const std::string& name : std::views::keys(scripts)) {
        std::string module = std::format("scripts.{}.{}", folder, name);
        std::ranges::replace(module, '/', '.');
        out += std::format("{}[{}] = require({}),\n", indent, jsonText(name), jsonText(module));
    }
    return out;
}

std::string scriptList(const StageMod& stage, const std::string& version) {
    return "\t\tscripts = {\n" +
           requireAll(stage.scripts, std::format("{}.{}", version, stage.stage), "\t\t\t") +
           "\t\t},\n";
}

std::string actorList(const Mod& mod) {
    const std::string folder = std::format("{}.{}", scriptsVersion(mod), kActorScripts);
    return "\nlocal actorScripts = {\n" + requireAll(mod.actorScripts, folder, "\t") + "}\n";
}

std::string luauText(const OptionValue& value) {
    if (const auto* text = std::get_if<std::string>(&value)) {
        return jsonText(*text);
    }
    if (const auto* number = std::get_if<double>(&value)) {
        return std::format("{}", *number);
    }
    return std::get<bool>(value) ? "true" : "false";
}

std::string valueList(const ScriptValues& values) {
    std::string out;
    for (const auto& [name, value] : values) {
        out += std::format("[{}] = {}, ", jsonText(name), luauText(value));
    }
    return out;
}

std::string systemList(const Mod& mod) {
    const std::string version = scriptsVersion(mod);
    std::string out = "\nlocal systems = {\n";
    for (const auto& [name, system] : mod.systems) {
        out += std::format("\t{{ name = {}, script = require({}), values = {{ {}}} }},\n",
                           jsonText(name),
                           jsonText(std::format("scripts.{}.{}.{}", version, kSystems, name)),
                           valueList(system.values));
    }
    return out + "}\n";
}

std::string useList(const Mod& mod) {
    const std::string folder = std::format("{}.{}", scriptsVersion(mod), kItemUses);
    return "\nlocal itemUses = {\n" + requireAll(usesOf(mod.items, mod.itemUses), folder, "\t") +
           "}\n";
}

std::string soundList(const Mod& mod) {
    std::string out = "\nlocal sounds = {\n";
    for (const std::string& file : std::views::keys(mod.sounds)) {
        out += std::format("\t{},\n", jsonText(file));
    }
    return out + "}\n";
}

std::string shaderList(const Mod& mod) {
    std::string out = "\nlocal shaders = {\n";
    for (const auto& [name, text] : mod.shaders) {
        const bool vertex = movesVertices(text);
        const std::string source = vertex ? text : onlyWorld(text);
        out += std::format(
            "\t{{ name = MOD_ID .. {}, register = Shaders.register_{}, source = {} }},\n",
            jsonText(" " + name), vertex ? "vertex" : "fragment", jsonText(source));
    }
    return out + "}\n";
}

std::string spotText(const Vec3& position) {
    return std::format("x = {}, y = {}, z = {}", position.x, position.y, position.z);
}

std::string linkList(const std::vector<PlaceLink>& links) {
    std::string out;
    for (const auto& [name, method, target] : links) {
        out += std::format("{{ name = {}, method = {}, {} }}, ", jsonText(name), jsonText(method),
                           spotText(target));
    }
    return out;
}

std::string placeList(const StageMod& stage) {
    std::string out = "\t\tplaced = {\n";
    for (const auto& [script, position, values, links] : stage.placed) {
        out +=
            std::format("\t\t\t{{ script = {}, {}, values = {{ {}}}, links = {{ {}}} }},\n",
                        jsonText(script), spotText(position), valueList(values), linkList(links));
    }
    return out + "\t\t},\n";
}

std::string stageList(const Mod& mod) {
    std::string out = "\nlocal stages = {\n";
    for (const StageMod& stage : mod.stages) {
        if (!stage.scripts.empty()) {
            out += std::format("\t[{}] = {{\n", jsonText(stage.stage)) +
                   scriptList(stage, scriptsVersion(mod)) + placeList(stage) + "\t},\n";
        }
    }
    return out + "}\n";
}

bool hasScripts(const Mod& mod) {
    return !mod.actorScripts.empty() || !mod.systems.empty() ||
           std::ranges::any_of(mod.stages,
                               [](const StageMod& stage) { return !stage.scripts.empty(); });
}

bool hasActions(const Mod& mod) {
    return !mod.menu.empty() || !mod.items.empty() || !mod.missions.empty();
}

bool playsSounds(const Mod& mod) {
    return hasScripts(mod) || hasActions(mod) || !mod.gameSounds.empty() || !mod.ownSounds.empty();
}

bool changesPlayer(const Mod& mod) {
    return std::ranges::any_of(std::views::keys(mod.overrides), isPlayerFile);
}

bool hasLargeRoom(const Mod& mod) {
    constexpr std::size_t kLarge = std::size_t{8} << 20U;
    return std::ranges::any_of(mod.stages, [](const StageMod& stage) {
        return std::ranges::any_of(std::views::values(stage.overrides),
                                   [](const Bytes& file) { return file.size() > kLarge; });
    });
}

struct Extras {
    bool scripted = false;
    bool lamps = false;
    bool probes = false;
    bool rooms = false;
    bool screens = false;
    bool music = false;
    bool creatures = false;
};

std::string lifecycle(const Mod& mod, const Extras& extras) {
    std::string init;
    std::string shutdown;
    if (hasActions(mod)) {
        init += std::format("\tlocal act = makeActions(tellScripts, Sounds.play{})\n",
                            mod.missions.empty() ? "" : ", Missions.begin");
    }
    if (playsSounds(mod)) {
        init += "\tSounds.start(MOD_ID)\n";
    }
    if (!mod.effects.empty()) {
        init += "\tEffects.start(self)\n";
    }
    if (!mod.cast.empty()) {
        init += "\tCast.start(self, tellScripts)\n";
        shutdown += "\tCast.stop()\n";
    }
    if (extras.creatures) {
        init += "\tCreatures.start(MOD_ID)\n";
        shutdown += "\tCreatures.stop(MOD_ID)\n";
    }
    if (extras.lamps) {
        init += "\tLamps.start(MOD_ID)\n";
    }
    if (extras.probes) {
        init += "\tProbes.start(MOD_ID)\n";
    }
    if (extras.rooms) {
        init += "\tRooms.start(MOD_ID)\n";
    }
    if (extras.screens) {
        init += "\tScreens.start(MOD_ID)\n";
        shutdown += "\tScreens.stop(MOD_ID)\n";
    }
    if (extras.music) {
        init += "\tMusic.start(MOD_ID)\n";
    }
    if (!mod.items.empty()) {
        init +=
            "\tItems.start(self, act, tellScripts)\n"
            "\tItemUses.start(self, Items, itemUses, act, { scripts = tellScripts, actor = "
            "tellActor, "
            "hears = hears })\n";
    }
    if (!menuOf(mod).empty()) {
        init += "\tMenu.start(MOD_ID, act, tellScripts)\n";
    }
    if (!mod.missions.empty()) {
        init += "\tMissions.start(self, act, tellScripts, Menu.showMissions)\n";
    }
    if (!mod.sounds.empty()) {
        init += std::format(
            "\tfor _, file in ipairs(sounds) do\n"
            "\t\tAssets.set_override(file, Assets.path(\"{}/\" .. file))\n"
            "\tend\n",
            kSounds);
    }
    for (const StageMod& stage : mod.stages) {
        if (stage.isNew) {
            const std::string name = jsonText(stage.stage);
            init += std::format("\tWorld.register_stage({}, {{ title = {}, path = {} }})\n", name,
                                jsonText(stage.title), jsonText("/res/Stage/" + stage.stage));
            shutdown += std::format("\tWorld.unregister_stage({})\n", name);
        }
    }
    if (extras.scripted) {
        init +=
            "\tHooks.onActorCreate(self, onCreate)\n"
            "\twatchHits(self)\n"
            "\tQuestions.start(MOD_ID)\n"
            "\tActorList.each(onCreate)\n"
            "\tstartSystems()\n"
            "\tEvents.on(\"stagekit:scripts\", eachScript)\n"
            "\tEvents.on(\"stagekit:test\", onTest)\n"
            "\tEvents.on(\"stagekit:measure\", onMeasure)\n";
        shutdown +=
            "\tstopSystems()\n"
            "\tEvents.off(\"stagekit:scripts\", eachScript)\n"
            "\tEvents.off(\"stagekit:test\", onTest)\n"
            "\tEvents.off(\"stagekit:measure\", onMeasure)\n";
    }
    if (changesPlayer(mod)) {
        init += "\tmakePlayerSpace(MOD_ID)\n";
    }
    if (!mod.shaders.empty()) {
        init +=
            "\tfor _, shader in ipairs(shaders) do\n"
            "\t\tshader.register(shader.name, shader.source)\n"
            "\tend\n"
            "\tShaders.apply()\n";
    }
    std::string out = "\nfunction M:init()\n" + init + "end\n";
    if (!shutdown.empty()) {
        out += "\nfunction M:shutdown()\n" + shutdown + "end\n";
    }
    return out;
}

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
    for (const auto& [name, text] : scripts) {
        writeText(safePath(root / "scripts" / version / folder, name + ".luau"),
                  withModulesFrom(text, modulesFolder(mod)));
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
        for (const auto& name : json::parse(readText(list)).get<std::vector<std::string>>()) {
            const fs::path file = safePath(folder, name);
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
        writeText(list, json(mod.rigs).dump());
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
    const json in = json::parse(readText(about), nullptr, false);
    return in.is_object() && in.value("id", json()) == id;
}

}  // namespace

std::string mainScript(const Mod& mod) {
    const Extras extras{.scripted = hasScripts(mod),
                        .lamps = !manyLamps(mod).empty(),
                        .probes = !lightProbes(mod).empty(),
                        .rooms = hasLargeRoom(mod),
                        .screens = !screensOf(mod).empty(),
                        .music = !musicPlaces(mod).empty(),
                        .creatures = !creaturesOf(mod).empty()};
    std::string out = "--!nocheck\n";
    if (extras.scripted) {
        out += embedded::kModules;
        out += std::format("local ActorList = require(\"{}\")\n", kActorListModule);
    }
    if (extras.scripted || std::ranges::any_of(mod.stages, &StageMod::isNew)) {
        out += "local World = require(\"Courage.World\")\n";
    }
    if (!mod.sounds.empty()) {
        out += "local Assets = require(\"Courage.Assets\")\n";
    }
    if (!mod.shaders.empty()) {
        out += "local Shaders = require(\"Courage.Shaders\")\n";
    }
    if (changesPlayer(mod)) {
        out += std::format("local makePlayerSpace = require(\"{}\")\n", kPlayerSpaceModule);
    }
    const auto requireModule = [&](std::string_view name, std::string_view module) {
        out += std::format("local {} = require(\"scripts.{}.{}\")\n", name, scriptsVersion(mod),
                           module);
    };
    if (hasActions(mod)) {
        requireModule("makeActions", kActionsModule);
    }
    if (playsSounds(mod)) {
        requireModule("Sounds", kSoundsModule);
    }
    if (!mod.effects.empty()) {
        requireModule("Effects", kEffectsModule);
    }
    if (!mod.cast.empty()) {
        requireModule("Cast", kCastModule);
    }
    if (extras.creatures) {
        requireModule("Creatures", kCreaturesModule);
    }
    if (extras.lamps) {
        requireModule("Lamps", kLampsModule);
    }
    if (extras.probes) {
        requireModule("Probes", kProbesModule);
    }
    if (extras.rooms) {
        requireModule("Rooms", kRoomsModule);
    }
    if (extras.screens) {
        requireModule("Screens", kScreensModule);
    }
    if (extras.music) {
        requireModule("Music", kMusicModule);
    }
    if (!mod.items.empty()) {
        requireModule("Items", kItemsModule);
        requireModule("ItemUses", kUsesModule);
    }
    if (!menuOf(mod).empty()) {
        requireModule("Menu", kMenuModule);
    }
    if (!mod.missions.empty()) {
        requireModule("Missions", kMissionsModule);
    }
    out += "\nlocal MOD_ID = " + jsonText(mod.info.id) + "\n";
    if (extras.scripted) {
        out += std::format("local LOG_NAME = \"{} \" .. MOD_ID\n", kLogName);
    }
    out += "\nlocal M = mod(MOD_ID)\n";
    if (!mod.sounds.empty()) {
        out += soundList(mod);
    }
    if (!mod.items.empty()) {
        out += useList(mod);
    }
    if (!mod.shaders.empty()) {
        out += shaderList(mod);
    }
    if (extras.scripted) {
        std::string scripts(embedded::kScripts);
        replaceAll(scripts, "@moments@", embedded::kMoments);
        out += stageList(mod) + actorList(mod) + systemList(mod) + scripts;
        out += embedded::kTellScripts;
        out += embedded::kQuestionScripts;
        out += embedded::kSoundScripts;
        if (extras.lamps) {
            out += embedded::kLampScripts;
        }
        if (!mod.items.empty()) {
            out += embedded::kItemScripts;
        }
        if (!menuOf(mod).empty()) {
            out += embedded::kMenuScripts;
        }
        if (!mod.missions.empty()) {
            out += embedded::kMissionScripts;
        }
    } else if (hasActions(mod) || !mod.cast.empty()) {
        out +=
            "\nlocal function tellScripts() end\nlocal function tellActor() end\n"
            "local function hears() return false end\n";
    }
    return out + lifecycle(mod, extras) + "\nreturn M\n";
}

void writeMod(const Mod& mod, const fs::path& folder) {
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
        writePlayerSpace(folder);
    }
    const fs::path entry = folder / "main.luau";
    const std::string script = mainScript(mod);
    if (!fs::exists(entry) || hasScripts(mod) || hasActions(mod) || readText(entry) != script) {
        writeText(entry, script);
    }
}

}  // namespace stagekit::courage
