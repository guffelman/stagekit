#include "stagekit/framework/script_modules.hpp"

#include <algorithm>
#include <format>
#include <regex>
#include <utility>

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
