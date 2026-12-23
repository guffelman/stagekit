#pragma once

#include <map>
#include <string>
#include <vector>

#include "import/gltf_file.hpp"
#include "stagekit/import/scene.hpp"

namespace stagekit::importer {

struct MeshParts {
    Model model;
    std::vector<std::string> surfaces;
};

class GltfMeshes {
public:
    GltfMeshes(const GltfFile& file, Lighting lighting) : file_(file), lighting_(lighting) {}

    [[nodiscard]] MeshParts read(std::size_t mesh);

private:
    struct TextureRef {
        Texture texture;
        std::string uvs = "TEXCOORD_0";
        Vec2 offset{0, 0};
        Vec2 scale{1, 1};
        float rotation = 0;
    };

    struct MeshMaterial {
        Material material;
        TextureRef texture;
        Vec4 color{1, 1, 1, 1};
        std::string surface = "default";
    };

    [[nodiscard]] const MeshMaterial& material(const Json& primitive);
    [[nodiscard]] MeshMaterial readMaterial(std::size_t index) const;
    [[nodiscard]] TextureRef readTextureRef(const Json& reference, bool translucent) const;
    [[nodiscard]] std::vector<Vertex> readTriangles(const Json& primitive,
                                                    const MeshMaterial& material) const;
    [[nodiscard]] std::vector<Vertex> readVertices(const Json& attributes,
                                                   const MeshMaterial& material) const;
    [[nodiscard]] static Vec2 transformUv(const Vec4& uv, const TextureRef& texture);

    const GltfFile& file_;
    Lighting lighting_;
    std::map<std::size_t, MeshMaterial> materials_;
};

}  // namespace stagekit::importer
