#pragma once

#include "stagekit/formats/model.hpp"

namespace stagekit {

[[nodiscard]] bool isLit(const Material& material);
[[nodiscard]] bool isSolid(const Material& material);
[[nodiscard]] bool takesLightmap(const Material& material);
[[nodiscard]] Vec3 middleColor(const Model& model, const Material& material);
void usePaintedColor(Mesh& mesh, const Material& material);
void colorFromVertices(Material& material);
void addLightmap(Material& material, std::size_t texture);

}  // namespace stagekit
