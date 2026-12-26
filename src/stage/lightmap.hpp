#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "stagekit/formats/image.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit {

struct FlatPart {
    std::size_t mesh = 0;
    std::vector<std::size_t> triangles;
    Vec3 origin;
    Vec3 normal;
    Vec3 across;
    Vec3 down;
    float wide = 0;
    float tall = 0;
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;
};

inline constexpr int kBlankCorner = 4;

struct Texel {
    int x = 0;
    int y = 0;
    Vec3 point;
    Vec3 normal;
    Vec3 paint;
};

struct LightSheet {
    int width = 0;
    int height = 0;
    float texel = 0;
    std::vector<FlatPart> parts;

    [[nodiscard]] std::vector<Texel> texels(const Model& model, const FlatPart& part) const;
    [[nodiscard]] Vec2 uv(const FlatPart& part, const Vec3& point) const;
};

[[nodiscard]] std::vector<FlatPart> findFlatParts(const Mesh& mesh, std::size_t index);
[[nodiscard]] std::optional<LightSheet> laidOut(std::vector<FlatPart> parts, float texel);

}  // namespace stagekit
