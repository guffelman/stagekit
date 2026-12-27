#pragma once

#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/formats/skeleton.hpp"
#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

using Color = std::array<std::uint8_t, 4>;

inline constexpr std::size_t kColorSets = 2;
inline constexpr std::size_t kUvSets = 8;
inline constexpr std::size_t kTextureSlots = 8;
inline constexpr std::size_t kMaterialRecordSize = 0x14C;

struct Vertex {
    Vec3 position;
    Vec3 normal;
    std::array<Color, kColorSets> colors{};
    std::array<Vec2, kUvSets> uvs{};
    bool operator==(const Vertex&) const = default;
};

enum class TextureFormat : std::uint8_t {
    I4 = 0,
    I8 = 1,
    IA4 = 2,
    IA8 = 3,
    RGB565 = 4,
    RGB5A3 = 5,
    RGBA8 = 6,
    C4 = 8,
    C8 = 9,
    C14X2 = 10,
    CMPR = 14,
};

struct Texture {
    std::string name;
    std::array<std::uint8_t, 0x20> header{};
    Bytes image;
    Bytes palette;

    [[nodiscard]] static Texture read(std::string name, ByteView data);
    [[nodiscard]] Bytes write() const;
    [[nodiscard]] bool external() const { return image.empty(); }
    [[nodiscard]] TextureFormat format() const { return static_cast<TextureFormat>(header[0]); }
    [[nodiscard]] int width() const { return header[2] << 8 | header[3]; }
    [[nodiscard]] int height() const { return header[4] << 8 | header[5]; }
    [[nodiscard]] std::uint8_t wrapS() const { return header[6]; }
    [[nodiscard]] std::uint8_t wrapT() const { return header[7]; }
    [[nodiscard]] std::uint8_t paletteFormat() const { return header[9]; }
    [[nodiscard]] std::uint8_t mipmaps() const { return header[0x18]; }
    bool operator==(const Texture&) const = default;
};

struct Material {
    std::string name;
    std::array<std::uint8_t, kMaterialRecordSize> record{};
    std::map<std::size_t, Bytes> values;
    Bytes indirect;
    std::array<std::optional<std::size_t>, kTextureSlots> textures{};

    [[nodiscard]] std::uint8_t byte(std::size_t field, std::size_t at) const;
    [[nodiscard]] std::optional<std::size_t> baseTexture() const;
    bool operator==(const Material&) const = default;
};

struct Mesh {
    std::size_t material = 0;
    std::size_t shape = 0;
    std::size_t joint = 0;
    std::uint8_t matrixType = 0;
    std::uint8_t farLevel = 0;
    std::array<bool, kUvSets> hasUvMatrices{};
    bool hasNormals = false;
    std::array<bool, kColorSets> hasColors{};
    std::array<bool, kUvSets> hasUvs{};
    std::vector<Vertex> vertices;
    std::vector<std::uint16_t> matrixIndices;
    bool operator==(const Mesh&) const = default;
};

struct Model {
    static constexpr std::size_t kMaxMeshes = 500;

    std::vector<Texture> textures;
    std::vector<Material> materials;
    std::vector<Mesh> meshes;
    Skeleton skeleton;

    [[nodiscard]] static Model read(ByteView data);
    [[nodiscard]] Bytes write() const;
    [[nodiscard]] Bytes writeSkinned() const;
    [[nodiscard]] std::vector<Model> splitSkinned() const;
    [[nodiscard]] Bytes writeOver(ByteView original) const;
    [[nodiscard]] std::size_t triangleCount() const;
    [[nodiscard]] Bounds bounds() const;
};

}  // namespace stagekit
