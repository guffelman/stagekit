#include "courage/mod/built_mod.hpp"

#include <map>
#include <ranges>
#include <tuple>
#include <vector>

#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

using StageScripts = std::tuple<std::map<std::string, std::string>, std::vector<ScriptPlace>,
                                std::vector<PlacedCreature>>;

std::map<std::string, Bytes> overridesOf(const Mod& mod) {
    std::map<std::string, Bytes> out = mod.overrides;
    for (const StageMod& stage : mod.stages) {
        for (const auto& [path, data] : stage.overrides) {
            out.insert_or_assign(path, data);
        }
    }
    return out;
}

std::map<std::string, StageScripts> stageScriptsOf(const Mod& mod) {
    std::map<std::string, StageScripts> out;
    for (const StageMod& stage : mod.stages) {
        if (!stage.scripts.empty() || !stage.creatures.empty()) {
            out[stage.stage] = {stage.scripts, stage.placed, stage.creatures};
        }
    }
    return out;
}

auto contentsOf(const Mod& mod) {
    return std::tie(mod.sounds, mod.gameSounds, mod.ownSounds, mod.actorScripts, mod.modules,
                    mod.shaders, mod.itemUses, mod.systems, mod.menu, mod.items, mod.missions,
                    mod.itemPictures);
}

}  // namespace

std::unique_ptr<IMod> BuiltMod::copy() const { return std::make_unique<BuiltMod>(*this); }

ModChange BuiltMod::changedFrom(const IMod& before) const {
    const Mod& old = courageMod(before);
    ModChange out;
    out.files = overridesOf(mod_) != overridesOf(old);
    out.textures = mod_.texturePacks != old.texturePacks;
    out.any = out.files || out.textures || contentsOf(mod_) != contentsOf(old) ||
              stageScriptsOf(mod_) != stageScriptsOf(old);
    return out;
}

void BuiltMod::replaceScript(std::string_view text, const std::string& with) {
    const auto replaceIn = [&](std::map<std::string, std::string>& scripts) {
        for (std::string& code : std::views::values(scripts)) {
            if (code == text) {
                code = with;
            }
        }
    };
    replaceIn(mod_.actorScripts);
    replaceIn(mod_.itemUses);
    for (StageMod& stage : mod_.stages) {
        replaceIn(stage.scripts);
    }
    for (ModSystem& system : std::views::values(mod_.systems)) {
        if (system.script == text) {
            system.script = with;
        }
    }
}

const Mod& courageMod(const IMod& mod) {
    const auto* built = dynamic_cast<const BuiltMod*>(&mod);
    if (built == nullptr) {
        fail("{} was made for another game", mod.info().name);
    }
    return built->mod();
}

}  // namespace stagekit
