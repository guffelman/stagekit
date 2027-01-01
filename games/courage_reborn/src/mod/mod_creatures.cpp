#include "mod/mod_creatures.hpp"

#include <nlohmann/json.hpp>

#include "courage/mod/creatures.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

json creatureRow(const StageMod& stage, const PlacedCreature& creature) {
    const auto& [x, y, z] = creature.position;
    json out{{"name", creature.name},
             {"archive", creature.archive},
             {"version", creatureVersion(stage.overrides, creature.archive)},
             {"position", {x, y, z}},
             {"angle", creature.angle},
             {"scale", creature.scale}};
    if (!creature.loops.empty()) {
        out["loops"] = creature.loops;
    }
    return out;
}

}  // namespace

std::string creaturesOf(const Mod& mod) {
    json out;
    for (const StageMod& stage : mod.stages) {
        for (const PlacedCreature& creature : stage.creatures) {
            out[stage.stage].push_back(creatureRow(stage, creature));
        }
    }
    return out.is_null() ? "" : out.dump();
}

}  // namespace stagekit
