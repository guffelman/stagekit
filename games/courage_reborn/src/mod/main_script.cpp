#include "mod/main_script.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <ranges>

#include "courage/embedded.hpp"
#include "courage/mod/actor_list.hpp"
#include "courage/mod/mod_items.hpp"
#include "courage/mod/player_files.hpp"
#include "mod/mod_contents.hpp"
#include "mod/mod_creatures.hpp"
#include "mod/mod_lamps.hpp"
#include "mod/mod_probes.hpp"
#include "mod/mod_screens.hpp"
#include "mod/shader_code.hpp"
#include "stagekit/formats/material_effect.hpp"
#include "stagekit/framework/script_modules.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/text.hpp"

namespace stagekit::courage {
namespace {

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

std::string shaderSource(const std::string& name, const std::string& text) {
    const bool vertex = movesVertices(text);
    if (name.starts_with(kMaterialEffects)) {
        if (vertex) {
            fail("the shader {} moves points, but the effect of a material can only color", name);
        }
        return onlyMaterial(name.substr(kMaterialEffects.size()), text);
    }
    return vertex ? text : onlyWorld(text);
}

std::string shaderList(const Mod& mod) {
    std::string out = "\nlocal shaders = {\n";
    for (const auto& [name, text] : mod.shaders) {
        const bool vertex = movesVertices(text);
        const std::string source = shaderSource(name, text);
        out += std::format(
            "\t{{ name = MOD_ID .. {}, register = Shaders.register_{}, source = {} }},\n",
            jsonText(" " + name), vertex ? "vertex" : "fragment", jsonText(source));
    }
    return out + "}\n";
}

std::string spotText(const Vec3& position) {
    return std::format("x = {}, y = {}, z = {}", position.x, position.y, position.z);
}

std::string whoText(const std::string& actor, std::optional<unsigned> room) {
    std::string out;
    if (!actor.empty()) {
        out += std::format(", actor = {}", jsonText(actor));
    }
    if (room) {
        out += std::format(", room = {}", *room);
    }
    return out;
}

std::string linkList(const std::vector<PlaceLink>& links) {
    std::string out;
    for (const auto& [name, method, target, actor, room] : links) {
        out += std::format("{{ name = {}, method = {}, {}{} }}, ", jsonText(name), jsonText(method),
                           spotText(target), whoText(actor, room));
    }
    return out;
}

std::string placeList(const StageMod& stage) {
    std::string out = "\t\tplaced = {\n";
    for (const auto& [script, position, values, links, actor, room] : stage.placed) {
        out += std::format("\t\t\t{{ script = {}, {}{}, values = {{ {}}}, links = {{ {}}} }},\n",
                           jsonText(script), spotText(position), whoText(actor, room),
                           valueList(values), linkList(links));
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

struct Extras {
    bool scripted = false;
    bool lamps = false;
    bool probes = false;
    std::string sharedTextures;
    bool rooms = false;
    bool screens = false;
    bool music = false;
    bool creatures = false;
    bool followed = false;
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
    if (!mod.rigs.empty()) {
        shutdown += "\tRigs.stop()\n";
    }
    if (extras.lamps) {
        init += "\tLamps.start(MOD_ID)\n";
    }
    if (extras.probes) {
        init += "\tProbes.start(MOD_ID)\n";
    }
    if (!extras.sharedTextures.empty()) {
        init += "\tSharedTextures()\n";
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
        shutdown += "\tItemUses.stop(self)\n\tItems.stop(self)\n";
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
            "\tEvents.on(\"scene_load\", onSceneLoad)\n"
            "\tEvents.on(\"scene_unload\", onSceneUnload)\n"
            "\tEvents.on(\"stagekit:scripts\", eachScript)\n"
            "\tEvents.on(\"stagekit:test\", onTest)\n"
            "\tEvents.on(\"stagekit:measure\", onMeasure)\n";
        shutdown +=
            "\tstopSystems()\n"
            "\tEvents.off(\"scene_load\", onSceneLoad)\n"
            "\tEvents.off(\"scene_unload\", onSceneUnload)\n"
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
    if (extras.followed) {
        init += "\tFollow.start()\n";
        shutdown += "\tFollow.stop()\n";
    }
    std::string out = "\nfunction M:init()\n" + init + "end\n";
    if (!shutdown.empty()) {
        out += "\nfunction M:shutdown()\n" + shutdown + "end\n";
    }
    return out;
}

}  // namespace

std::string mainScript(const Mod& mod, const std::string& sharedTextures) {
    const Extras extras{
        .scripted = hasScripts(mod),
        .lamps = !manyLamps(mod).empty(),
        .probes = !lightProbes(mod).empty(),
        .sharedTextures = sharedTextures,
        .rooms = hasLargeRoom(mod),
        .screens = !screensOf(mod).empty(),
        .music = !musicPlaces(mod).empty(),
        .creatures = !creaturesOf(mod).empty(),
        .followed = hasScripts(mod) || !mod.items.empty() || !creaturesOf(mod).empty()};
    std::string out = "--!nocheck\n";
    if (extras.scripted) {
        out += embedded::kModules;
        out += std::format("local ActorList = require(\"{}\")\n", kActorListModule);
    }
    if (extras.followed) {
        out += "local Follow = require(\"stagekit_follow\")\n";
    }
    if (extras.scripted || std::ranges::any_of(mod.stages, &StageMod::isNew)) {
        out += "local World = require(\"Courage.World\")\n";
    }
    if (!mod.sounds.empty()) {
        out += "local Assets = require(\"Courage.Assets\")\n";
    }
    if (!mod.rigs.empty()) {
        out += "local Rigs = require(\"stagekit_rig\")\n";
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
    if (!extras.sharedTextures.empty()) {
        requireModule("SharedTextures", extras.sharedTextures);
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

}  // namespace stagekit::courage
