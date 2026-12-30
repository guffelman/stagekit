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

[[nodiscard]] bool isTranslucent(const Material& material);
[[nodiscard]] bool needsOrder(const Material& material);
void setAlphaMode(Material& out, AlphaMode mode);
[[nodiscard]] Material plainMaterial(std::string name, const MaterialStyle& style);

enum class StrandLayer { Core, Edge };
void addStrands(Material& material, StrandLayer layer);
void addScrolling(Material& material, std::uint8_t slot);

}  // namespace stagekit
