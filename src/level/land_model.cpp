#include "stagekit/level/land_model.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <utility>

#include "stagekit/level/land_file.hpp"
#include "stagekit/stage/mixed_ground.hpp"
#include "stagekit/stage/shapes.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::level {
namespace {

static_assert(kPaintNames.size() == kMixedTextures);

constexpr std::array<unsigned, kPaintNames.size()> kGroundMaterials{4, 1, 2, 3, 13};
constexpr float kUnitsPerRepeat = 500;

const Texture* findTexture(const Model& model, std::string_view material) {
    const auto found = std::ranges::find(model.materials, material, &Material::name);
    if (found == model.materials.end() || !found->textures[0]) {
        return nullptr;
    }
    return &model.textures.at(*found->textures[0]);
}

const Texture& paintTexture(const stagekit::Scene& scene, std::string_view paint) {
    for (const SceneObject& object : scene.objects) {
        if (const auto* texture = findTexture(object.model, paint)) {
            return *texture;
        }
    }
    fail("{} has no material called {}", kPaintsFile, paint);
}

void addShares(Model& model, const Land& land) {
    Mesh& mesh = model.meshes.front();
    mesh.hasColors[1] = true;
    for (Vertex& vertex : mesh.vertices) {
        vertex.colors[1] = mixColor(land.nearest(vertex.position.x, vertex.position.z).shares);
    }
}

std::uint16_t mainPaint(const Land& land, const Triangle& triangle) {
    PaintShares total{};
    for (const Vec3& corner : triangle.corners) {
        const PaintShares& shares = land.nearest(corner.x, corner.z).shares;
        std::ranges::transform(total, shares, total.begin(), std::plus{});
    }
    return static_cast<std::uint16_t>(std::ranges::max_element(total) - total.begin());
}

Collision solidLand(const Land& land, Collision shape) {
    shape.surfaces.rows.clear();
    for (const unsigned material : kGroundMaterials) {
        shape.surfaces.rows.push_back(Surface{}.withMaterial(material));
    }
    for (Triangle& triangle : shape.triangles) {
        triangle.surface = mainPaint(land, triangle);
    }
    return shape;
}

}  // namespace

Look readPaints(const std::filesystem::path& file) {
    const auto scene = stagekit::Scene::read(file, Lighting::World);
    std::vector<Texture> textures;
    for (const std::string_view paint : kPaintNames) {
        textures.push_back(paintTexture(scene, paint));
    }
    Look out = mixedLook(std::move(textures));
    out.unitsPerRepeat = kUnitsPerRepeat;
    return out;
}

CustomModel landModel(const Land& land, const Look& paints, const std::string& model) {
    constexpr float kHalf = Land::kHalfSize;
    Model mesh = shapes::terrain(paints, {-kHalf, -kHalf, kHalf, kHalf}, Land::kSpacing,
                                 [&](float x, float z) { return land.nearest(x, z).height; });
    addShares(mesh, land);
    CustomModel out;
    out.key = modelKey(model);
    out.shape = shapes::toCollision(mesh);
    out.solid = solidLand(land, out.shape);
    out.scene = sceneOf(std::move(mesh));
    return out;
}

}  // namespace stagekit::level
