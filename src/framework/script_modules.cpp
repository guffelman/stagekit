#include "stagekit/framework/script_modules.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <ranges>
#include <regex>
#include <utility>

#include "stagekit/framework/mod.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

const std::regex& sharedRequire() {
    static const std::regex kRequire(R"re(require\("([\w-]+/shared/[\w/-]+)"\))re");
    return kRequire;
}

}  // namespace

std::set<std::string> sharedModules(const std::string& script) {
    std::set<std::string> out;
    for (std::sregex_iterator at(script.begin(), script.end(), sharedRequire()), end; at != end;
         ++at) {
        out.insert((*at)[1]);
    }
    return out;
}

ScriptTexts gatherModules(std::vector<std::string> scripts, const ReadModule& read) {
    ScriptTexts out;
    while (!scripts.empty()) {
        const std::string text = std::move(scripts.back());
        scripts.pop_back();
        for (const std::string& name : sharedModules(text)) {
            if (out.contains(name)) {
                continue;
            }
            if (auto found = read(name)) {
                scripts.push_back(out[name] = std::move(*found));
            }
        }
    }
    return out;
}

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

std::string withModulesFrom(const std::string& script, std::string_view folder) {
    std::string out;
    std::size_t done = 0;
    for (std::sregex_iterator at(script.begin(), script.end(), sharedRequire()), end; at != end;
         ++at) {
        std::string module = (*at)[1];
        std::ranges::replace(module, '/', '.');
        const auto start = static_cast<std::size_t>(at->position());
        out +=
            script.substr(done, start - done) + std::format("require(\"{}.{}\")", folder, module);
        done = start + static_cast<std::size_t>(at->length());
    }
    return out + script.substr(done);
}

}  // namespace stagekit
