#include "link/link_mod.hpp"

#include <array>
#include <format>
#include <nlohmann/json.hpp>
#include <utility>

#include "link/messages.hpp"
#include "stagekit/game/actor_list.hpp"
#include "stagekit/game/player_files.hpp"
#include "stagekit/link/game_link.hpp"
#include "stagekit/stage/mod.hpp"
#include "stagekit/utility/files.hpp"
#include "utility/embedded.hpp"
#include "utility/text.hpp"

namespace stagekit::link {
namespace {

using nlohmann::json;

constexpr std::string_view kCommandFolder = "stagekit_commands";

std::array<std::pair<std::string_view, std::string_view>, 16> linkModules() {
    return {{{"actor_classes", embedded::kActorClasses},
             {"console", embedded::kConsole},
             {"edits", embedded::kEdits},
             {"flow", embedded::kFlow},
             {"freeze", embedded::kFreeze},
             {"looks", embedded::kLooks},
             {"menu", embedded::kMenu},
             {"player", embedded::kPlayer},
             {"profile", embedded::kProfile},
             {"record", embedded::kRecord},
             {"report", embedded::kReport},
             {"shapes", embedded::kShapes},
             {"suite", embedded::kSuite},
             {"tests", embedded::kTests},
             {"travel", embedded::kTravel},
             {"watch", embedded::kWatch}}};
}

json liveSettings() {
    const json settings = json::parse(embedded::kActorSettings);
    json actors = json::object();
    for (const auto& [name, source] : settings.at("actors").items()) {
        if (settings.at("live").contains(source)) {
            actors[name] = source;
        }
    }
    return {{"actors", actors}, {"live", settings.at("live")}};
}

}  // namespace

LinkMod::LinkMod(const std::filesystem::path& mods) : folder_(mods / kLinkMod) {
    std::filesystem::remove_all(folder_ / kCommandFolder);
}

void LinkMod::write(std::uint16_t port, std::string_view key,
                    const std::optional<StartPlace>& start) const {
    const std::string id(kLinkMod);
    std::string script(embedded::kLinkScript);
    replaceAll(script, "@mod@", jsonText(id));
    replaceAll(script, "@port@", std::to_string(port));
    replaceAll(script, "@key@", jsonText(key));
    replaceAll(script, "@start@",
               start ? std::format("Json.decode({})", jsonText(toJson(*start).dump())) : "nil");
    writeText(folder_ / "main.luau", script);
    writeText(folder_ / "mod.json",
              modJson({.id = id, .name = id, .description = "Lets the stage editor see the game"}));
    std::string popup(embedded::kLinkPopup);
    replaceAll(popup, "@mod@", jsonText(id));
    writeText(folder_ / "creact/popup.bundle.js", popup);
    for (const auto& [name, text] : linkModules()) {
        writeText(folder_ / std::format("stagekit_{}.luau", name), text);
    }
    std::string liveWords(embedded::kLiveWords);
    replaceAll(liveWords, "@settings@", jsonText(liveSettings().dump()));
    writeText(folder_ / "stagekit_live_words.luau", liveWords);
    writeActorList(folder_);
    writePlayerSpace(folder_);
}

bool LinkMod::isBeside(std::string_view mod) const {
    return std::filesystem::is_directory(folder_.parent_path() / mod);
}

std::string LinkMod::writeTests(const std::vector<TestScript>& scripts, const ReadModule& read) {
    const std::string name = std::format("suite{}", ++lastSuite_);
    const std::string suite = std::format("{}.{}", kCommandFolder, name);
    const std::string shared = suite + ".shared";
    const std::filesystem::path folder = folder_ / kCommandFolder / name;
    std::string list = "return {\n";
    std::vector<std::string> codes;
    for (const TestScript& script : scripts) {
        codes.push_back(script.code);
        const std::string module =
            std::format("test{}_{}", codes.size(), script.file.substr(script.file.rfind('/') + 1));
        writeText(folder / (module + ".luau"), withModulesFrom(script.code, shared));
        for (const std::string& test : script.tests) {
            list += std::format("\t{{ module = {}, name = {} }},\n",
                                jsonText(std::format("{}.{}", suite, module)), jsonText(test));
        }
    }
    for (const auto& [module, code] : gatherModules(std::move(codes), read)) {
        writeText(folder / "shared" / (module + ".luau"), withModulesFrom(code, shared));
    }
    writeText(folder / "list.luau", list + "}\n");
    return suite + ".list";
}

std::string LinkMod::writeCommand(std::string_view code) {
    const std::string name = std::format("{}.line{}", kCommandFolder, ++lastCommand_);
    const auto write = [&](std::string_view kind, std::string_view before) {
        std::string script(embedded::kCommand);
        replaceAll(script, "@code@", std::format("{}{}", before, code));
        writeText(folder_ / kCommandFolder / std::format("line{}{}.luau", lastCommand_, kind),
                  script);
    };
    write("value", "return ");
    write("action", "");
    return name;
}

}  // namespace stagekit::link
