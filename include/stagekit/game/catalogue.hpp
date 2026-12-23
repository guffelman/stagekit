#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "stagekit/game/game_data.hpp"

namespace stagekit {

struct ModelEntry {
    std::string archive;
    std::string name;
    std::size_t triangles = 0;
    Bounds bounds;
    std::vector<std::string> materials;
    std::vector<std::string> collisions;
};

struct ModelSearch {
    std::vector<ModelEntry> found;
    std::vector<std::string> skipped;
};

[[nodiscard]] ModelSearch findModels(GameData& game, std::string_view words);
[[nodiscard]] std::string toJson(const std::vector<ModelEntry>& entries);

}  // namespace stagekit
