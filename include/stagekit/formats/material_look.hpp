#pragma once

#include <map>
#include <optional>
#include <string>

#include "stagekit/formats/model.hpp"

namespace stagekit {

enum class AlphaMode { Opaque, Mask, Blend };

// The settings of a material that make sense to change by hand. A color is only listed when the
// material uses it, and the alpha mode is empty when the game mixes its own.
struct MaterialLook {
    std::optional<AlphaMode> alpha;
    bool doubleSided = false;
    std::map<std::string, Color> colors;
    bool operator==(const MaterialLook&) const = default;
};

[[nodiscard]] MaterialLook lookOf(const Material& material);
void setLook(Material& material, const MaterialLook& look);

}  // namespace stagekit
