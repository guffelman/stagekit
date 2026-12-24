#include "stagekit/game/player_files.hpp"

#include <algorithm>
#include <array>
#include <format>

#include "stagekit/utility/files.hpp"
#include "utility/embedded.hpp"
#include "utility/text.hpp"

namespace stagekit {
namespace {

constexpr std::array<std::string_view, 8> kArchives{"Kmdl", "Bmdl",  "Zmdl",  "Mmdl",
                                                    "Wmdl", "CWShd", "SWShd", "HyShd"};

}  // namespace

bool isPlayerFile(std::string_view path) {
    return std::ranges::any_of(kArchives, [&](std::string_view archive) {
        return path.find(std::format("/{}.arc", archive)) != std::string_view::npos;
    });
}

void writePlayerSpace(const std::filesystem::path& mod) {
    std::string list;
    for (const std::string_view archive : kArchives) {
        list += std::format("{} = true, ", archive);
    }
    std::string script(embedded::kPlayerSpace);
    replaceAll(script, "@archives@", list);
    writeText(mod / std::format("{}.luau", kPlayerSpaceModule), script);
}

}  // namespace stagekit
