#include <algorithm>
#include <map>

#include "formats/model_blocks.hpp"

namespace stagekit::model {
namespace {

constexpr std::size_t kNamesAt = 0x10;
constexpr std::size_t kHeaderSize = 0x20;
constexpr std::size_t kHasPalette = 0x08;
constexpr std::size_t kPaletteColors = 0x0A;
constexpr std::size_t kPaletteOffset = 0x0C;
constexpr std::size_t kImageOffset = 0x1C;
constexpr std::size_t kImagePadding = 24;

std::size_t imageSize(const Texture& texture, int levels) {
    const TileSize tile = tileSize(texture.format());
    int width = texture.width();
    int height = texture.height();
    if (width == 0 || height == 0) {
        fail("texture {} has no size", texture.name);
    }
    std::size_t tiles = 0;
    for (int level = 0; level < levels; ++level) {
        tiles += static_cast<std::size_t>((width + tile.width - 1) / tile.width) *
                 static_cast<std::size_t>((height + tile.height - 1) / tile.height);
        width = std::max(1, width / 2);
        height = std::max(1, height / 2);
    }
    return tiles * tile.bytes;
}

}  // namespace

ByteView largestLevel(const Texture& texture) {
    return ByteView(texture.image).first(imageSize(texture, 1));
}

TileSize tileSize(TextureFormat format) {
    switch (format) {
        case TextureFormat::I4:
        case TextureFormat::C4:
        case TextureFormat::CMPR: return {8, 8, 32};
        case TextureFormat::I8:
        case TextureFormat::IA4:
        case TextureFormat::C8: return {8, 4, 32};
        case TextureFormat::IA8:
        case TextureFormat::RGB565:
        case TextureFormat::RGB5A3:
        case TextureFormat::C14X2: return {4, 4, 32};
        case TextureFormat::RGBA8: return {4, 4, 64};
    }
    fail("texture format {} is not known", static_cast<int>(format));
}

std::vector<Texture> readTextures(const Reader& block) {
    const std::size_t count = block.at<std::uint16_t>(kCountAt);
    const std::size_t headers = block.at<std::uint32_t>(0x0C);
    const std::vector<std::string> names = readNames(block, block.at<std::uint32_t>(kNamesAt));
    std::vector<Texture> textures;
    for (std::size_t index = 0; index < count; ++index) {
        const std::size_t start = headers + index * kHeaderSize;
        const std::string name =
            index < names.size() ? names[index] : std::format("texture{}", index);
        textures.push_back(Texture::read(name, block.slice(start, block.size() - start)));
    }
    return textures;
}

Bytes writeTextures(const std::vector<Texture>& textures) {
    Writer block = beginBlock("TEX1");
    block.put<std::uint16_t>(textures.size());
    block.put<std::uint16_t>(0xFFFF);
    block.put<std::uint32_t>(kHeaderSize);
    block.align(kHeaderSize);
    std::vector<std::string> names;
    for (const Texture& texture : textures) {
        block.putBytes(texture.header);
        names.push_back(texture.name);
    }
    std::map<Bytes, std::size_t> offsets;
    const auto add = [&](std::size_t header, std::size_t field, const Bytes& data) {
        const auto [found, added] = offsets.try_emplace(data, block.size());
        if (added) {
            block.putBytes(data);
            block.fill(kImagePadding);
            block.align(kAlignment);
        }
        block.patch<std::uint32_t>(header + field, found->second - header);
    };
    for (std::size_t index = 0; index < textures.size(); ++index) {
        const std::size_t header = kHeaderSize + index * kHeaderSize;
        if (!textures[index].palette.empty()) {
            add(header, kPaletteOffset, textures[index].palette);
        }
        if (!textures[index].external()) {
            add(header, kImageOffset, textures[index].image);
        }
    }
    block.patch<std::uint32_t>(kNamesAt, block.size());
    block.putBytes(writeNames(names));
    return finishBlock(std::move(block));
}

}  // namespace stagekit::model

namespace stagekit {

Texture Texture::read(std::string name, ByteView data) {
    const Reader in(data);
    Texture out;
    out.name = std::move(name);
    std::ranges::copy(in.slice(0, model::kHeaderSize), out.header.begin());
    if (const auto offset = in.at<std::uint32_t>(model::kImageOffset); offset != 0) {
        const ByteView image =
            in.slice(offset, model::imageSize(out, std::max<int>(1, out.mipmaps())));
        out.image.assign(image.begin(), image.end());
        const std::size_t colors = in.at<std::uint16_t>(model::kPaletteColors);
        if (out.header[model::kHasPalette] != 0 && colors != 0) {
            const ByteView palette =
                in.slice(in.at<std::uint32_t>(model::kPaletteOffset), colors * 2);
            out.palette.assign(palette.begin(), palette.end());
        }
    }
    std::fill_n(out.header.begin() + model::kPaletteOffset, 4, std::uint8_t{0});
    std::fill_n(out.header.begin() + model::kImageOffset, 4, std::uint8_t{0});
    return out;
}

Bytes Texture::write() const {
    Writer out;
    out.putBytes(header);
    out.patch<std::uint32_t>(model::kImageOffset, out.size());
    out.putBytes(image);
    if (!palette.empty()) {
        out.patch<std::uint32_t>(model::kPaletteOffset, out.size());
        out.putBytes(palette);
    }
    return out.take();
}

}  // namespace stagekit
