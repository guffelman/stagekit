#include "stagekit/game/actor_list.hpp"

#include <format>

#include "stagekit/utility/files.hpp"
#include "utility/embedded.hpp"

namespace stagekit {

void writeActorList(const std::filesystem::path& mod) {
    writeText(mod / std::format("{}.luau", kActorListModule), embedded::kActorList);
    writeText(mod / "stagekit_memory.luau", embedded::kMemory);
}

}  // namespace stagekit
