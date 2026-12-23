#pragma once

#include "stagekit/stage/mod.hpp"

namespace stagekit {

[[nodiscard]] bool buildMod(const ModInfo& mod, const Stage& stage,
                            const std::filesystem::path& folder, const GameData* game);

}  // namespace stagekit
