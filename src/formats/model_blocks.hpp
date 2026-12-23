#pragma once

#include <optional>
#include <string>
#include <vector>

#include "stagekit/formats/model.hpp"

namespace stagekit::model {

inline constexpr std::size_t kFileHeaderSize = 0x20;
inline constexpr std::size_t kAlignment = 0x20;
inline constexpr std::size_t kCountAt = 0x08;

namespace attribute {

inline constexpr std::uint32_t kMatrixIndex = 0;
inline constexpr std::uint32_t kPosition = 9;
inline constexpr std::uint32_t kNormal = 10;
inline constexpr std::uint32_t kColor0 = 11;
inline constexpr std::uint32_t kUv0 = 13;
inline constexpr std::uint32_t kCount = 21;
inline constexpr std::uint32_t kEnd = 0xFF;

}  // namespace attribute

enum class NumberType : std::uint32_t { U8, S8, U16, S16, F32 };
enum class ColorType : std::uint32_t { RGB565, RGB8, RGBX8, RGBA4, RGBA6, RGBA8 };
enum class IndexType : std::uint32_t { None, Direct, Index8, Index16 };
enum class Primitive : std::uint8_t { Quads = 0x80, Triangles = 0x90, Strip = 0x98, Fan = 0xA0 };
enum class HierarchyNode : std::uint16_t { End, Open, Close, Joint = 0x10, Material, Shape };

struct TileSize {
    int width;
    int height;
    std::size_t bytes;
};

[[nodiscard]] TileSize tileSize(TextureFormat format);

[[nodiscard]] std::size_t arrayField(std::uint32_t attribute);

[[nodiscard]] Writer beginBlock(std::string_view tag);
[[nodiscard]] Bytes finishBlock(Writer block);

[[nodiscard]] std::vector<std::string> readNames(const Reader& block, std::size_t offset);
[[nodiscard]] Bytes writeNames(const std::vector<std::string>& names);

[[nodiscard]] std::vector<Texture> readTextures(const Reader& block);
[[nodiscard]] Bytes writeTextures(const std::vector<Texture>& textures);

[[nodiscard]] std::vector<Material> readMaterials(const Reader& block);
[[nodiscard]] Bytes writeMaterials(const std::vector<Material>& materials);

[[nodiscard]] Skeleton readSkeleton(const Reader& joints, const std::optional<Reader>& envelopes,
                                    const Reader& draw);

}  // namespace stagekit::model
