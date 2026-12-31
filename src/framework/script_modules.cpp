#include "stagekit/framework/script_modules.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <utility>

#include "stagekit/framework/script_tokens.hpp"

namespace stagekit {
namespace {

constexpr std::string_view kShared = "/shared/";

struct SharedRequire {
    std::size_t start = 0;
    std::size_t end = 0;
    std::string module;
};

bool isShared(std::string_view module) {
    const std::size_t folder = module.find(kShared);
    return folder != std::string_view::npos && folder > 0 &&
           folder + kShared.size() < module.size() &&
           std::ranges::all_of(
               module, [](char c) { return isWordPart(c) || c == '-' || c == '/'; });
}

void addRequires(std::vector<SharedRequire>& out, std::string_view script, std::string_view code,
                 std::vector<std::string_view>& inside) {
    const auto placeOf = [&](std::string_view token) {
        return static_cast<std::size_t>(token.data() - script.data());
    };
    std::string_view before;
    for (Tokens tokens(code); !tokens.now().empty();) {
        const std::string_view word = tokens.now();
        if (word.starts_with('`')) {
            std::ranges::copy(readInterpolation(word).code, std::back_inserter(inside));
        }
        const bool isCall = word == "require" && before != "." && before != ":";
        before = word;
        tokens.next();
        if (!isCall) {
            continue;
        }
        const bool hasBrackets = tokens.take("(");
        const std::string_view name = tokens.now();
        if (!isQuoted(name) || !isShared(name.substr(1, name.size() - 2))) {
            continue;
        }
        std::string_view last = name;
        if (hasBrackets) {
            last = tokens.next();
            if (last != ")") {
                continue;
            }
        }
        out.push_back({placeOf(word), placeOf(last) + last.size(),
                       std::string(name.substr(1, name.size() - 2))});
    }
}

std::vector<SharedRequire> sharedRequires(std::string_view script) {
    std::vector<SharedRequire> out;
    std::vector<std::string_view> parts{script};
    while (!parts.empty()) {
        const std::string_view code = parts.back();
        parts.pop_back();
        addRequires(out, script, code, parts);
    }
    std::ranges::sort(out, {}, &SharedRequire::start);
    return out;
}

}  // namespace

std::set<std::string> sharedModules(const std::string& script) {
    std::set<std::string> out;
    for (SharedRequire& found : sharedRequires(script)) {
        out.insert(std::move(found.module));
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
    for (auto& [start, end, module] : sharedRequires(script)) {
        std::ranges::replace(module, '/', '.');
        out +=
            script.substr(done, start - done) + std::format("require(\"{}.{}\")", folder, module);
        done = end;
    }
    return out + script.substr(done);
}

}  // namespace stagekit
