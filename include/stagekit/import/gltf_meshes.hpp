#pragma once

#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/import/gltf_file.hpp"
#include "stagekit/import/gltf_shapes.hpp"
#include "stagekit/import/painted_detail.hpp"
#include "stagekit/import/scene_object.hpp"

namespace stagekit::importer {

struct TextureList {
    std::string file;
    std::map<std::string, std::string> donors;
};

[[nodiscard]] std::filesystem::path textureListFile(const std::filesystem::path& model);

struct MeshParts {
    Model model;
    std::vector<std::vector<Influence>> influences;
    std::vector<std::optional<std::size_t>> pictures;
    std::vector<SurfaceName> surfaces;
};

class GltfMeshes {
public:
    GltfMeshes(const GltfFile& file, Lighting lighting, TextureList list = {})
        : file_(file), lighting_(lighting), list_(std::move(list)) {}

    [[nodiscard]] MeshParts read(const Json& node);
    [[nodiscard]] MeshParts read(std::size_t mesh);

private:
    [[nodiscard]] MeshParts read(const Json& mesh, const std::vector<float>& shapes);

    struct TextureRef {
        Texture texture;
        std::optional<std::size_t> picture;
        UvPlace uvs;
    };

    struct MeshMaterial {
        Material material;
        TextureRef texture;
        std::optional<Texture> shine;
        std::optional<TextureRef> glow;
        std::uint8_t glowSlot = 0;
        Vec4 color{1, 1, 1, 1};
        SurfaceName surface;
    };

    [[nodiscard]] const MeshMaterial& material(const Json& primitive);
    [[nodiscard]] MeshMaterial readMaterial(std::size_t index) const;
    [[nodiscard]] const Json& textureOf(const Json& reference) const;
    [[nodiscard]] std::string imageName(std::size_t source) const;
    [[nodiscard]] Image paintedImage(const Json& reference) const;
    [[nodiscard]] std::optional<Texture> readShine(const Json& material,
                                                   const Json& reference) const;
    [[nodiscard]] SurfaceDetail readDetail(const Json& material, const Json& reference) const;
    void addLight(const Json& entry, const Json& picture, MeshMaterial& out) const;
    [[nodiscard]] TextureRef readTextureRef(const Json& reference, const Image& image,
                                            TextureFormat format) const;
    [[nodiscard]] std::vector<Vertex> readVertices(const Json& attributes,
                                                   const MeshMaterial& material) const;

    const GltfFile& file_;
    Lighting lighting_;
    TextureList list_;
    std::map<std::size_t, MeshMaterial> materials_;
};

}  // namespace stagekit::importer
