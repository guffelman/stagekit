#pragma once

#include <string>

#include "stagekit/formats/lighting.hpp"
#include "stagekit/formats/material_look.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit {

struct MaterialStyle {
    AlphaMode alphaMode = AlphaMode::Opaque;
    Lighting lighting = Lighting::Plain;
    bool doubleSided = false;
};

void setAlphaMode(Material& out, AlphaMode mode);
[[nodiscard]] Material plainMaterial(std::string name, const MaterialStyle& style);

}  // namespace stagekit
