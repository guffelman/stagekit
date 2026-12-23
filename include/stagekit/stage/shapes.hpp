#pragma once

#include <functional>
#include <span>
#include <string>
#include <vector>

#include "stagekit/game/game_data.hpp"

namespace stagekit::shapes {

using HeightAt = std::function<float(float x, float z)>;
using PointFilter = std::function<bool(float x, float z)>;
using PointAt = std::function<Vec3(float across, float down)>;

struct Area {
    float minX;
    float minZ;
    float maxX;
    float maxZ;
};

[[nodiscard]] Model terrain(const Look& look, const Area& area, float spacing,
                            const HeightAt& height, const PointFilter& keep = {});
[[nodiscard]] Model path(const Look& look, std::span<const Vec3> centers, float width,
                         const HeightAt& height);
[[nodiscard]] Model wall(const Look& look, std::span<const Vec3> path, float height);
[[nodiscard]] Model box(const Look& look, const Vec3& size);
[[nodiscard]] Model sheet(const Look& look, int columns, int rows, const PointAt& at);
[[nodiscard]] Model boulder(const Look& look, const Vec3& size, std::uint32_t seed);
[[nodiscard]] Collision toCollision(const Model& model, const Surface& surface = {});

}  // namespace stagekit::shapes
