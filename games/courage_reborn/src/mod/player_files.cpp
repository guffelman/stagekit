#include "courage/mod/player_files.hpp"

#include <algorithm>
#include <array>
#include <format>

#include "courage/embedded.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/text.hpp"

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

std::string playerSpace() {
    std::string list;
    for (const std::string_view archive : kArchives) {
        list += std::format("{} = true, ", archive);
    }
    std::string script(courage::embedded::kPlayerSpace);
    replaceAll(script, "@archives@", list);
    return script;
}

}  // namespace stagekit
