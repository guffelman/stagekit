#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/import/gltf_file.hpp"
#include "stagekit/import/painted_detail.hpp"
#include "stagekit/import/scene_object.hpp"

namespace stagekit::importer {

struct Influence {
    std::array<std::uint16_t, 4> joints{};
    std::array<float, 4> amounts{1, 0, 0, 0};
};

struct MeshParts {
    Model model;
    std::vector<std::vector<Influence>> influences;
    std::vector<std::optional<std::size_t>> pictures;
    std::vector<SurfaceName> surfaces;
};

class GltfMeshes {
public:
    GltfMeshes(const GltfFile& file, Lighting lighting) : file_(file), lighting_(lighting) {}

    [[nodiscard]] MeshParts read(std::size_t mesh);

private:
    struct TextureRef {
        Texture texture;
        std::optional<std::size_t> picture;
        std::string uvs = "TEXCOORD_0";
        Vec2 offset{0, 0};
        Vec2 scale{1, 1};
        float rotation = 0;
    };

    struct MeshMaterial {
        Material material;
        TextureRef texture;
        std::optional<Texture> shine;
        Vec4 color{1, 1, 1, 1};
        SurfaceName surface;
    };

    [[nodiscard]] const MeshMaterial& material(const Json& primitive);
    [[nodiscard]] MeshMaterial readMaterial(std::size_t index) const;
    [[nodiscard]] const Json& textureOf(const Json& reference) const;
    [[nodiscard]] std::optional<Texture> readShine(const Json& material,
                                                   const Json& reference) const;
    [[nodiscard]] SurfaceDetail readDetail(const Json& material, const Json& reference) const;
    [[nodiscard]] TextureRef readTextureRef(const Json& reference, const Image& image,
                                            TextureFormat format) const;
    void addShapeKeys(std::vector<Vertex>& vertices, const Json& primitive,
                      const std::vector<float>& amounts) const;
    [[nodiscard]] std::vector<std::size_t> cornersOf(const Json& primitive,
                                                     std::size_t count) const;
    [[nodiscard]] std::vector<Influence> readInfluences(const Json& attributes,
                                                        std::size_t count) const;
    [[nodiscard]] std::vector<Vertex> readVertices(const Json& attributes,
                                                   const MeshMaterial& material) const;
    [[nodiscard]] static Vec2 transformUv(const Vec4& uv, const TextureRef& texture);

    const GltfFile& file_;
    Lighting lighting_;
    std::map<std::size_t, MeshMaterial> materials_;
};

}  // namespace stagekit::importer
