#pragma once

#include "courage/mod/mod.hpp"
#include "courage/stage/own_effects.hpp"

namespace stagekit {

[[nodiscard]] bool usesEffects(const Mod& mod);
void addEffects(Mod& mod, const EffectSet& effects);

}  // namespace stagekit
