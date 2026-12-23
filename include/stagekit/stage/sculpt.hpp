#pragma once

#include <array>
#include <functional>

#include "stagekit/stage/shapes.hpp"

namespace stagekit::shapes {

using Corners = std::array<Vec3, 3>;
using TriangleFilter = std::function<bool(const Corners& corners)>;
using Painter = std::function<Color(const Vertex& vertex)>;

void tileTexture(Model& model, const Vec2& times);
void paint(Model& model, const Painter& painter);
[[nodiscard]] Model withLook(const Model& model, const Look& look);
[[nodiscard]] Model dropTransparent(const Model& model);
[[nodiscard]] Model filtered(const Model& model, const TriangleFilter& filter);
[[nodiscard]] Model doubleSided(const Model& model);
[[nodiscard]] Model withSkirt(const Model& model, float below, float depth);

}  // namespace stagekit::shapes
