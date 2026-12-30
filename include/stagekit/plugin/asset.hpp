#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "stagekit/formats/alpha_mode.hpp"
#include "stagekit/formats/image.hpp"
#include "stagekit/utility/math.hpp"
#include "stagekit/utility/vertex.hpp"

namespace stagekit {

struct AssetPicture {
    std::string name;
    Image image;
};

struct AssetMaterial {
    std::string name;
    std::array<float, 4> color{1, 1, 1, 1};
    std::array<float, 3> glow{};
    float rough = 1;
    float metal = 0;
    AlphaMode alpha = AlphaMode::Opaque;
    bool bothSides = false;
    std::optional<std::size_t> colorPicture;
    std::optional<std::size_t> normalPicture;
    std::optional<std::size_t> surfacePicture;
    std::optional<std::size_t> glowPicture;
    bool operator==(const AssetMaterial&) const = default;
};

struct AssetMesh {
    std::size_t material = 0;
    bool hasNormals = false;
    bool hasColors = false;
    std::size_t uvSets = 0;
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> triangles;
    bool operator==(const AssetMesh&) const = default;
};

struct AssetPart {
    std::string name;
    bool drawn = true;
    bool solid = true;
    int level = 0;
    std::optional<float> distance;
    Matrix place;
    std::vector<AssetMesh> meshes;
};

struct ModelAsset {
    std::vector<AssetPart> parts;
    std::vector<AssetMaterial> materials;
    std::vector<AssetPicture> pictures;
};

struct PictureAsset {
    Image image;
};

struct Asset {
    std::filesystem::path source;
    std::variant<ModelAsset, PictureAsset> content;
    std::vector<std::string> lost;
};

}  // namespace stagekit
