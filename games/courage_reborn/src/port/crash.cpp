#include "port/crash_file.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string_view>

#include "courage/embedded.hpp"

namespace stagekit::courage {
namespace {

using nlohmann::json;

constexpr std::string_view kScripts = "luau_execute";
constexpr std::string_view kScriptCall = "augment_call";
constexpr std::string_view kForeignCall = "ffi_call";
constexpr std::string_view kFileLoader = "dRes_info_c::";
constexpr std::string_view kActorStart = "da";
constexpr std::string_view kActorEnd = "_c";
constexpr std::string_view kSourceStart = "d_a_";

std::string plain(std::string_view name) {
    std::string out;
    for (const char letter : name) {
        if (letter != '_') {
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
        }
    }
    return out;
}

std::map<std::string, std::string> readTitles() {
    const json titles = json::parse(embedded::kNames).at("actors");
    const json settings = json::parse(embedded::kActorSettings);
    std::map<std::string, std::string> out;
    for (const auto& [name, source] : settings.at("actors").items()) {
        const auto file = source.get<std::string>();
        out.emplace(plain(file.substr(kSourceStart.size())), titles.value(name, name));
    }
    for (const auto& [name, title] : titles.items()) {
        for (const std::string_view kind : {"", "npc", "obj", "e", "b", "tag"}) {
            out.emplace(std::string(kind) + plain(name), title.get<std::string>());
        }
    }
    return out;
}

std::string titleOf(std::string_view type) {
    static const std::map<std::string, std::string> titles = readTitles();
    const std::string name =
        plain(type.substr(kActorStart.size(), type.size() - kActorStart.size() - kActorEnd.size()));
    if (name == "alink") {
        return "Link";
    }
    const auto found = titles.find(name);
    return found == titles.end() ? std::string(type) : std::format("{} ({})", found->second, type);
}

std::optional<std::string_view> actorIn(std::string_view call) {
    const std::string_view type = call.substr(0, call.find("::"));
    if (type.size() == call.size() || !type.starts_with(kActorStart) ||
        !type.ends_with(kActorEnd)) {
        return std::nullopt;
    }
    return type;
}

std::string calledByScript(const std::vector<std::string>& calls) {
    const auto bridge = std::ranges::find_if(calls, [](const std::string& call) {
        return call.starts_with(kScriptCall) || call.starts_with(kForeignCall);
    });
    return bridge == calls.begin() || bridge == calls.end() ? std::string() : *std::prev(bridge);
}

std::string placeOf(const Crash& crash, const Doing& doing) {
    const std::vector<std::string>& calls = crash.calls;
    const auto runs = [&](std::string_view name) {
        return std::ranges::any_of(
            calls, [&](const std::string& call) { return call.find(name) != std::string::npos; });
    };
    if (runs(kScripts)) {
        const std::string script = doing.script.empty() ? "a script" : doing.script;
        const std::string called = calledByScript(calls);
        return called.empty() ? script : std::format("{}, which called {}", script, called);
    }
    if (runs(kFileLoader) && !doing.file.empty()) {
        return std::format("{}.arc, while it loaded that file", doing.file);
    }
    for (const std::string& call : calls) {
        if (const auto type = actorIn(call)) {
            return std::format("{}, in {}", titleOf(*type), call.substr(type->size() + 2));
        }
    }
    return calls.empty() ? "an unknown place" : calls.front();
}

}  // namespace

std::string explainCrash(const Crash& crash, const Doing& doing) {
    return std::format("The game crashed in {}", placeOf(crash, doing));
}

}  // namespace stagekit::courage
