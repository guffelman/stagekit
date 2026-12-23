#pragma once

#include <filesystem>
#include <string>

#include "stagekit/stage/stage.hpp"

namespace stagekit {

struct ModInfo {
    std::string id;
    std::string name;
    std::string description;
    std::string version = "0.1.0";
    std::string author;
};

[[nodiscard]] std::string modJson(const ModInfo& mod);
void writeMod(const ModInfo& mod, const Stage& stage, const std::filesystem::path& folder);
[[nodiscard]] bool buildMod(const ModInfo& mod, const Stage& stage,
                            const std::filesystem::path& folder, const GameData* game);

}  // namespace stagekit
