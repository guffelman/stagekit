#pragma once

#include "stagekit/framework/mod.hpp"
#include "stagekit/stage/own_effects.hpp"

namespace stagekit {

[[nodiscard]] bool usesEffects(const Mod& mod);
void addEffects(Mod& mod, const EffectSet& effects);

}  // namespace stagekit
