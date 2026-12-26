#pragma once

#include <array>
#include <string_view>

#include "stagekit/utility/names.hpp"

namespace stagekit::level {

enum class ModelUse { Solid, Shown, Water, Barrier, Creature };
inline constexpr std::array<std::string_view, 5> kModelUses{"solid", "shown", "water", "barrier",
                                                            "creature"};

[[nodiscard]] inline ModelUse readUse(std::string_view name) {
    return fromName<ModelUse>(kModelUses, "model use", name);
}
[[nodiscard]] constexpr std::string_view nameOf(ModelUse use) {
    return kModelUses[static_cast<std::size_t>(use)];
}

}  // namespace stagekit::level
