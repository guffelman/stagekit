#include "link/link_setup.hpp"

#include <array>
#include <format>
#include <nlohmann/json.hpp>
#include <utility>

#include "courage/embedded.hpp"
#include "courage/mod/player_files.hpp"
#include "courage/port/game_options.hpp"
#include "courage/stage/mod.hpp"
#include "mod/script_libraries.hpp"
#include "stagekit/link/game_link.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/text.hpp"

namespace stagekit::courage {
namespace {

using nlohmann::json;

constexpr std::array<std::pair<std::string_view, const std::string_view&>, 17> kModules{{
    {"actor_classes", embedded::kActorClasses},
    {"console", embedded::kConsole},
    {"doing", embedded::kDoing},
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
    {"watch", embedded::kWatch},
}};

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

std::string liveWords() {
    std::string out(embedded::kLiveWords);
    replaceAll(out, "@settings@", jsonText(liveSettings().dump()));
    return out;
}

}  // namespace

LinkSetup linkSetup() {
    const std::string id(kLinkMod);
    LinkSetup out{.command = std::string(embedded::kCommand), .readOptions = readOptions};
    out.files = {
        {"main.luau", std::string(embedded::kLinkScript)},
        {"mod.json",
         modJson({.id = id, .name = id, .description = "Lets the stage editor see the game"})},
        {"creact/popup.bundle.js", std::string(embedded::kLinkPopup)},
        {"stagekit_live_words.luau", liveWords()},
        {std::format("{}.luau", kPlayerSpaceModule), playerSpace()},
    };
    for (const auto& [name, text] : kModules) {
        out.files.emplace(std::format("stagekit_{}.luau", name), text);
    }
    for (const auto& [name, text] : scriptLibraries()) {
        out.files.emplace(std::format("{}.luau", name), text);
    }
    return out;
}

}  // namespace stagekit::courage
