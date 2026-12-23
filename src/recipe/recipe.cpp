#include "stagekit/recipe/recipe.hpp"

#include <algorithm>
#include <iostream>
#include <string_view>

#include "stagekit/preview/photo_plan.hpp"
#include "stagekit/stage/gaps.hpp"
#include "stagekit/stage/mod.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

int usage(const std::vector<Recipe>& recipes) {
    std::cerr << "usage: DISC OUTPUT [STAGE...]\nstages:\n";
    for (const Recipe& recipe : recipes) {
        std::cerr << "  " << recipe.stage << "  " << recipe.title << '\n';
    }
    return 2;
}

const Recipe& recipeFor(const std::vector<Recipe>& recipes, std::string_view stage) {
    const auto found = std::ranges::find(recipes, stage, &Recipe::stage);
    if (found == recipes.end()) {
        fail("there is no stage {}", stage);
    }
    return *found;
}

void writeGaps(const Stage& stage, const std::filesystem::path& target) {
    std::string text;
    std::size_t places = 0;
    for (const Room& room : stage.rooms()) {
        for (const Gap& gap : findGaps(room)) {
            text += std::format(
                "room {}: {} {} at {:.0f} {:.0f} {:.0f}, {:.0f} deep, seen {} "
                "times, first from {:.0f} {:.0f} {:.0f}\n",
                room.id(), describe(gap.kind), gap.material, gap.position.x, gap.position.y,
                gap.position.z, gap.depth, gap.count, gap.from.x, gap.from.y, gap.from.z);
            ++places;
        }
    }
    writeText(target, text);
    std::cout << stage.name() << ": " << places
              << " places where what is drawn and what is solid differ, see " << target.string()
              << '\n';
}

bool buildRecipe(const Recipe& recipe, GameData& game, const std::filesystem::path& output) {
    Stage stage(recipe.stage, recipe.title);
    recipe.build(stage, game);
    preview::writePreviews(stage, output / "previews", recipe.views);
    preview::PhotoPlan::of(stage, recipe.views, recipe.route)
        .write(output / "views" / (recipe.stage + ".json"));
    writeGaps(stage, output / "gaps" / (recipe.stage + ".txt"));
    return buildMod({.id = recipe.modId, .name = recipe.title, .description = recipe.description},
                    stage, output / recipe.modId, &game);
}

bool buildAll(const std::vector<Recipe>& recipes, const std::vector<std::string_view>& names,
              const std::filesystem::path& disc, const std::filesystem::path& output) {
    std::vector<Recipe> chosen;
    for (const std::string_view name : names) {
        chosen.push_back(recipeFor(recipes, name));
    }
    if (chosen.empty()) {
        chosen = recipes;
    }
    GameData game(disc);
    bool passed = true;
    for (const Recipe& recipe : chosen) {
        if (!buildRecipe(recipe, game, output)) {
            passed = false;
        }
    }
    return passed;
}

}  // namespace

int runRecipes(int argc, char** argv, const std::vector<Recipe>& recipes) {
    if (argc < 3) {
        return usage(recipes);
    }
    try {
        if (std::string_view(argv[1]) == "--id") {
            std::cout << recipeFor(recipes, argv[2]).modId << '\n';
            return 0;
        }
        return buildAll(recipes, {argv + 3, argv + argc}, argv[1], argv[2]) ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}

}  // namespace stagekit
