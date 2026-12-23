#pragma once

#include <string>

#include "stagekit/formats/lighting.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit {

enum class AlphaMode { Opaque, Mask, Blend };

struct MaterialStyle {
    AlphaMode alphaMode = AlphaMode::Opaque;
    Lighting lighting = Lighting::Plain;
    bool doubleSided = false;
};

[[nodiscard]] Material plainMaterial(std::string name, const MaterialStyle& style);

}  // namespace stagekit
