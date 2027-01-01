#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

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
void addMove(Material& material, std::uint8_t slot, std::vector<TextureTransform> frames);
[[nodiscard]] std::uint8_t addCoordinate(Material& material, std::uint8_t uvs);
struct GlowPicture {
    std::uint8_t slot = 0;
    std::uint8_t coordinate = 0;
};
void addGlow(Material& material, const std::array<float, 3>& color,
             std::optional<GlowPicture> picture = std::nullopt);

}  // namespace stagekit
