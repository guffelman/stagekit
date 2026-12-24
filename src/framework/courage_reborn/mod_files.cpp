#include "framework/courage_reborn/mod_files.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <nlohmann/json.hpp>
#include <ranges>

#include "framework/courage_reborn/shader_code.hpp"
#include "stagekit/game/actor_list.hpp"
#include "stagekit/game/player_files.hpp"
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
constexpr std::string_view kSounds = "sounds";
constexpr std::string_view kOnlyWorld = "if (u_fogParams.x != 0.0) {\n";

std::string scriptsVersion(const Mod& mod) {
    std::string all = mod.info.id;
    const auto addAll = [&](const std::map<std::string, std::string>& scripts) {
        for (const auto& [name, text] : scripts) {
            all += std::format("{}\n{}\n", name, text);
        }
    };
    addAll(mod.actorScripts);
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
        const std::string module = std::format("scripts.{}.{}", folder, name);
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
        const std::string source = vertex ? text : std::string(kOnlyWorld) + text + "\n}\n";
        out += std::format(
            "\t{{ name = MOD_ID .. {}, register = Shaders.register_{}, source = {} }},\n",
            jsonText(" " + name), vertex ? "vertex" : "fragment", jsonText(source));
    }
    return out + "}\n";
}

std::string placeList(const StageMod& stage) {
    std::string out = "\t\tplaced = {\n";
    for (const auto& [script, position] : stage.placed) {
        out += std::format("\t\t\t{{ script = {}, x = {}, y = {}, z = {} }},\n", jsonText(script),
                           position.x, position.y, position.z);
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
    return !mod.actorScripts.empty() || std::ranges::any_of(mod.stages, [](const StageMod& stage) {
        return !stage.scripts.empty();
    });
}

bool changesPlayer(const Mod& mod) {
    return std::ranges::any_of(std::views::keys(mod.overrides), isPlayerFile);
}

std::string lifecycle(const Mod& mod, bool scripted) {
    std::string init;
    std::string shutdown;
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
    if (scripted) {
        init += "\tHooks.onActorCreate(self, onCreate)\n\tActorList.each(onCreate)\n";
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

void writeScripts(const std::map<std::string, std::string>& scripts, const fs::path& folder) {
    for (const auto& [name, text] : scripts) {
        writeText(safePath(folder, name + ".luau"), text);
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
    const bool scripted = hasScripts(mod);
    std::string out = "--!nocheck\n";
    if (scripted) {
        out += embedded::kModules;
        out += std::format("local ActorList = require(\"{}\")\n", kActorListModule);
    }
    if (scripted || std::ranges::any_of(mod.stages, &StageMod::isNew)) {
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
    out += "\nlocal MOD_ID = " + jsonText(mod.info.id) + "\n";
    if (scripted) {
        out += std::format("local LOG_NAME = \"{} \" .. MOD_ID\n", kLogName);
    }
    out += "\nlocal M = mod(MOD_ID)\n";
    if (!mod.sounds.empty()) {
        out += soundList(mod);
    }
    if (!mod.shaders.empty()) {
        out += shaderList(mod);
    }
    if (scripted) {
        out += stageList(mod) + actorList(mod) + std::string(embedded::kScripts);
    }
    return out + lifecycle(mod, scripted) + "\nreturn M\n";
}

void writeMod(const Mod& mod, const fs::path& folder) {
    if (!isOurs(folder, mod.info.id)) {
        fail("{} holds something other than this mod", folder.string());
    }
    replaceText(folder / "mod.json", modJson(mod.info));
    const fs::path overrides = folder / "assets/overrides";
    const fs::path sounds = folder / "assets" / kSounds;
    fs::remove_all(overrides);
    fs::remove_all(sounds);
    fs::remove_all(folder / "scripts");
    writeFiles(mod.overrides, overrides);
    writeFiles(mod.sounds, sounds);
    const fs::path scripts = folder / "scripts" / scriptsVersion(mod);
    writeScripts(mod.actorScripts, scripts / kActorScripts);
    for (const StageMod& stage : mod.stages) {
        writeFiles(stage.overrides, overrides);
        writeScripts(stage.scripts, scripts / stage.stage);
    }
    if (hasScripts(mod)) {
        writeActorList(folder);
    }
    if (changesPlayer(mod)) {
        writePlayerSpace(folder);
    }
    const fs::path entry = folder / "main.luau";
    const std::string script = mainScript(mod);
    if (!fs::exists(entry) || hasScripts(mod) || readText(entry) != script) {
        writeText(entry, script);
    }
}

}  // namespace stagekit::courage
