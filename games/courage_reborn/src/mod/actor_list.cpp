#include "courage/mod/actor_list.hpp"

#include <format>

#include "mod/script_libraries.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {

void writeActorList(const std::filesystem::path& mod) {
    for (const auto& [name, text] : scriptLibraries()) {
        writeText(mod / std::format("{}.luau", name), text);
    }
}

}  // namespace stagekit
