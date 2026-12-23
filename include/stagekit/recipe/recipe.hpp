#pragma once

#include <functional>
#include <string>
#include <vector>

#include "stagekit/game/game_data.hpp"
#include "stagekit/preview/views.hpp"

namespace stagekit {

struct Recipe {
    std::string modId;
    std::string stage;
    std::string title;
    std::string description;
    std::function<void(Stage&, GameData&)> build;
    std::vector<preview::View> views;
    std::vector<Vec3> route;
};

[[nodiscard]] int runRecipes(int argc, char** argv, const std::vector<Recipe>& recipes);

}  // namespace stagekit
