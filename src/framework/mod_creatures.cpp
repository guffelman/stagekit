#include "framework/mod_creatures.hpp"

#include <nlohmann/json.hpp>

namespace stagekit {
namespace {

using nlohmann::json;

json creatureRow(const PlacedCreature& creature) {
    const auto& [x, y, z] = creature.position;
    return {{"archive", creature.archive},
            {"position", {x, y, z}},
            {"angle", creature.angle},
            {"scale", creature.scale}};
}

}  // namespace

std::string creaturesOf(const Mod& mod) {
    json out;
    for (const StageMod& stage : mod.stages) {
        for (const PlacedCreature& creature : stage.creatures) {
            out[stage.stage].push_back(creatureRow(creature));
        }
    }
    return out.is_null() ? "" : out.dump();
}

}  // namespace stagekit
