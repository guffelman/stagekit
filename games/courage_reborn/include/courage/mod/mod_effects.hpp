#pragma once

#include "courage/stage/own_effects.hpp"
#include "stagekit/framework/mod.hpp"

namespace stagekit {

[[nodiscard]] bool usesEffects(const Mod& mod);
void addEffects(Mod& mod, const EffectSet& effects);

}  // namespace stagekit
