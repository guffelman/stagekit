#include "link/link_mod.hpp"

#include <array>
#include <format>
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

constexpr std::string_view kCommandFolder = "stagekit_commands";

std::array<std::pair<std::string_view, std::string_view>, 10> linkModules() {
    return {{{"actor_classes", embedded::kActorClasses},
             {"console", embedded::kConsole},
             {"edits", embedded::kEdits},
             {"freeze", embedded::kFreeze},
             {"looks", embedded::kLooks},
             {"menu", embedded::kMenu},
             {"player", embedded::kPlayer},
             {"report", embedded::kReport},
             {"travel", embedded::kTravel},
             {"watch", embedded::kWatch}}};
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
    writeActorList(folder_);
    writePlayerSpace(folder_);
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
