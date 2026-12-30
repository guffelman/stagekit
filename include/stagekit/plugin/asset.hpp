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
#include "stagekit/plugin/surface_layers.hpp"
#include "stagekit/utility/math.hpp"
#include "stagekit/utility/vertex.hpp"

namespace stagekit {

struct AssetPicture {
    std::string name;
    Image image;
    std::string key;
};

enum class Finish { Plain, Decal, Glass, Water, Leaf, Cable };

struct AssetPalette {
    std::size_t picture = 0;
    std::size_t channel = 0;
    std::optional<std::size_t> mask;
    bool operator==(const AssetPalette&) const = default;
};

struct LeafCut {
    float lowest = 1;
    float strength = 1;
    float edge = 0;
    float edgePower = 0;
    bool wholeWhenSmall = false;
    bool operator==(const LeafCut&) const = default;
};

struct AssetMaterial {
    std::string name;
    std::array<float, 4> color{1, 1, 1, 1};
    std::array<float, 3> glow{};
    float rough = 1;
    float metal = 0;
    AlphaMode alpha = AlphaMode::Opaque;
    Finish finish = Finish::Plain;
    bool bothSides = false;
    std::optional<std::size_t> colorPicture;
    std::optional<std::size_t> normalPicture;
    std::optional<std::size_t> surfacePicture;
    std::optional<std::size_t> glowPicture;
    std::optional<AssetPalette> palette;
    std::optional<SurfaceLayers> layers;
    std::optional<SurfaceDirt> dirt;
    SurfaceFade fade;
    bool fadesByVertex = false;
    std::optional<LeafCut> leafCut;
    SurfaceRecolor recolor;
    SurfaceThrough through;
    bool operator==(const AssetMaterial&) const = default;
};

struct AssetMesh {
    std::size_t material = 0;
    bool hasNormals = false;
    std::array<bool, kColorSets> hasColors{};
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

enum class SidesLayout : std::uint8_t { UpperHalf };

struct ManySides {
    SidesLayout layout = SidesLayout::UpperHalf;
    std::size_t across = 8;
    float dip = 0;
    Vec3 middle;
    float halfWidth = 0;
    float halfHeight = 0;
    Vec3 pole{0, 1, 0};
    Vec3 first{1, 0, 0};
    Vec3 up{0, 1, 0};
    std::size_t colorPicture = 0;
    std::size_t normalPicture = 0;
    std::optional<std::size_t> surfacePicture;
    std::vector<std::array<float, 4>> boxes;
};

struct ModelAsset {
    std::vector<AssetPart> parts;
    std::vector<AssetMaterial> materials;
    std::vector<AssetPicture> pictures;
    std::optional<ManySides> manySides;
    std::vector<std::string> problems;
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
