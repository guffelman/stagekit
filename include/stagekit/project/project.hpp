#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/stage/mod.hpp"

namespace stagekit {

struct RoomSource {
    unsigned id = 0;
    std::filesystem::path scene;
    std::vector<unsigned> loads;
};

struct Footstep {
    unsigned material = 0;
    unsigned variant = 0;
    unsigned sound = 0;
};

struct Project {
    std::string name;
    std::string title;
    std::string sky;
    StageSettings settings;
    ModInfo mod;
    std::vector<RoomSource> rooms;
    std::vector<Exit> exits;
    std::map<std::string, Surface> surfaces;
    std::vector<Footstep> footsteps;

    [[nodiscard]] static Project load(const std::filesystem::path& folder);
    static void create(const std::filesystem::path& folder, const std::string& name);
    [[nodiscard]] Stage build(GameData* game) const;
};

}  // namespace stagekit
