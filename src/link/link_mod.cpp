#include "link/link_mod.hpp"

#include <array>
#include <format>
#include <nlohmann/json.hpp>
#include <utility>

#include "link/messages.hpp"
#include "stagekit/link/game_link.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/text.hpp"

namespace stagekit::link {
namespace {

constexpr std::string_view kCommandFolder = "stagekit_commands";

}  // namespace

LinkMod::LinkMod(const std::filesystem::path& mods, LinkSetup setup)
    : folder_(mods / kLinkMod), setup_(std::move(setup)) {
    std::filesystem::remove_all(folder_ / kCommandFolder);
}

void LinkMod::write(std::uint16_t port, std::string_view key,
                    const std::optional<StartPlace>& start) const {
    const std::array<std::pair<std::string_view, std::string>, 4> values{{
        {"@mod@", jsonText(kLinkMod)},
        {"@port@", std::to_string(port)},
        {"@key@", jsonText(key)},
        {"@start@",
         start ? std::format("Json.decode({})", jsonText(toJson(*start).dump())) : "nil"},
    }};
    for (const auto& [name, text] : setup_.files) {
        std::string file = text;
        for (const auto& [word, value] : values) {
            replaceAll(file, word, value);
        }
        writeText(folder_ / name, file);
    }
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
        std::string script = setup_.command;
        replaceAll(script, "@code@", std::format("{}{}", before, code));
        writeText(folder_ / kCommandFolder / std::format("line{}{}.luau", lastCommand_, kind),
                  script);
    };
    write("value", "return ");
    write("action", "");
    return name;
}

}  // namespace stagekit::link
