#include "courage/mod/mod.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <ranges>
#include <utility>

#include "stagekit/utility/error.hpp"

namespace stagekit {

std::string cueList(const std::set<std::string>& cues) {
    std::string out;
    for (const std::string& cue : cues) {
        const std::size_t slash = cue.find('/');
        out += std::format("\t[\"{}\"] = require(\"{}/shared/cues{}\"),\n", cue,
                           cue.substr(0, slash), cue.substr(slash));
    }
    return out;
}

void addModules(Mod& mod, const ReadModule& read) {
    std::vector<std::string> scripts;
    const auto addAll = [&](const ScriptTexts& texts) {
        std::ranges::copy(std::views::values(texts), std::back_inserter(scripts));
    };
    addAll(mod.actorScripts);
    addAll(mod.itemUses);
    scripts.push_back(cueList(mod.cues));
    for (const ModSystem& system : std::views::values(mod.systems)) {
        scripts.push_back(system.script);
    }
    for (const StageMod& stage : mod.stages) {
        addAll(stage.scripts);
    }
    mod.modules = gatherModules(std::move(scripts), [&](const std::string& name) {
        auto found = read(name);
        if (!found) {
            fail("the shared script {} is missing", name);
        }
        return found;
    });
}

}  // namespace stagekit
