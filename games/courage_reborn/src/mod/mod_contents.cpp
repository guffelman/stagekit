#include "mod/mod_contents.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <nlohmann/json.hpp>
#include <ranges>

#include "courage/mod/player_files.hpp"
#include "stagekit/framework/script_modules.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit::courage {
namespace {

using nlohmann::json;

}  // namespace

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

std::string menuOf(const Mod& mod) {
    if (!mod.menu.empty() || mod.missions.empty()) {
        return mod.menu;
    }
    return json{{"title", mod.info.name},
                {"pieces", {{{"kind", "missions"}, {"text", "Missions"}}}}}
        .dump();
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

}  // namespace stagekit::courage
