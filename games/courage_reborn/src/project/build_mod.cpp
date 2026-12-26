#include "project/build_mod.hpp"

#include <iostream>

namespace stagekit {
namespace {

void printSummary(const Stage& stage) {
    for (const Room& room : stage.rooms()) {
        std::size_t triangles = 0;
        for (const ModelBatch& batch : room.models()) {
            triangles += batch.model().triangleCount();
        }
        std::cout << stage.name() << " room " << room.id() << ": " << triangles << " drawn, "
                  << room.collision().triangles.size() << " solid, " << room.actors().size()
                  << " actors\n";
    }
}

}  // namespace

bool buildMod(const ModInfo& mod, const Stage& stage, const std::filesystem::path& folder,
              const GameData* game) {
    const std::vector<std::string> problems = stage.problems(game);
    for (const std::string& problem : problems) {
        std::cerr << stage.name() << ": " << problem << '\n';
    }
    if (!problems.empty()) {
        return false;
    }
    writeMod(mod, stage, folder);
    printSummary(stage);
    std::cout << "built " << folder.string() << '\n';
    return true;
}

}  // namespace stagekit
