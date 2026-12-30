#include "stagekit/formats/image.hpp"

#include <algorithm>
#include <array>

#include "formats/blend.hpp"
#include "formats/model_blocks.hpp"

namespace stagekit {
namespace {

enum class PaletteFormat : std::uint8_t { IA8, RGB565, RGB5A3 };

std::uint8_t expand(std::uint16_t value, unsigned shift, unsigned bits) {
    const unsigned mask = (1U << bits) - 1U;
    return static_cast<std::uint8_t>((value >> shift & mask) * 255U / mask);
}

Color rgb565(std::uint16_t v) { return {expand(v, 11, 5), expand(v, 5, 6), expand(v, 0, 5), 255}; }

Color rgb5a3(std::uint16_t v) {
    if ((v & 0x8000U) != 0) {
        return {expand(v, 10, 5), expand(v, 5, 5), expand(v, 0, 5), 255};
    }
    return {expand(v, 8, 4), expand(v, 4, 4), expand(v, 0, 4), expand(v, 12, 3)};
}

Color gray(std::uint8_t value, std::uint8_t alpha) { return {value, value, value, alpha}; }

std::array<Color, 4> cmprColors(std::uint16_t first, std::uint16_t second) {
    const Color a = rgb565(first);
    const Color b = rgb565(second);
    if (first > second) {
        return {a, b, blend(a, b, 2, 1), blend(a, b, 1, 2)};
    }
    const Color middle = blend(a, b, 1, 1);
    return {a, b, middle, {middle[0], middle[1], middle[2], 0}};
}

class Decoder {
public:
    explicit Decoder(const Texture& texture)
        : texture_(texture), in_(texture.image), image_(texture.width(), texture.height()) {}

    Image decode() {
        switch (texture_.format()) {
            case TextureFormat::I4: decodeTiles<&Decoder::i4>(); break;
            case TextureFormat::I8: decodeTiles<&Decoder::i8>(); break;
            case TextureFormat::IA4: decodeTiles<&Decoder::ia4>(); break;
            case TextureFormat::IA8: decodeTiles<&Decoder::ia8>(); break;
            case TextureFormat::RGB565: decodeTiles<&Decoder::rgb565>(); break;
            case TextureFormat::RGB5A3: decodeTiles<&Decoder::rgb5a3>(); break;
            case TextureFormat::RGBA8: decodeTiles<&Decoder::rgba8>(); break;
            case TextureFormat::C4: decodeTiles<&Decoder::c4>(); break;
            case TextureFormat::C8: decodeTiles<&Decoder::c8>(); break;
            case TextureFormat::C14X2: decodeTiles<&Decoder::c14x2>(); break;
            case TextureFormat::CMPR: decodeCmpr(); break;
            default: fail("texture format {} is not known", texture_.header[0]);
        }
        return std::move(image_);
    }

private:
    [[nodiscard]] std::uint8_t byte(std::size_t at, int i) const {
        return in_.at<std::uint8_t>(at + static_cast<std::size_t>(i));
    }
    [[nodiscard]] std::uint16_t word(std::size_t at, int i) const {
        return in_.at<std::uint16_t>(at + static_cast<std::size_t>(i) * 2);
    }
    [[nodiscard]] std::uint8_t nibble(std::size_t at, int i) const {
        return i % 2 == 0 ? byte(at, i / 2) >> 4U : byte(at, i / 2) & 0xFU;
    }
    [[nodiscard]] Color i4(std::size_t at, int i) const {
        const auto v = static_cast<std::uint8_t>(nibble(at, i) * 17);
        return gray(v, v);
    }
    [[nodiscard]] Color i8(std::size_t at, int i) const { return gray(byte(at, i), byte(at, i)); }
    [[nodiscard]] Color ia4(std::size_t at, int i) const {
        const std::uint8_t v = byte(at, i);
        return gray(static_cast<std::uint8_t>((v & 0xFU) * 17),
                    static_cast<std::uint8_t>((v >> 4U) * 17));
    }
    [[nodiscard]] Color ia8(std::size_t at, int i) const {
        return gray(byte(at, i * 2 + 1), byte(at, i * 2));
    }
    [[nodiscard]] Color rgb565(std::size_t at, int i) const {
        return stagekit::rgb565(word(at, i));
    }
    [[nodiscard]] Color rgb5a3(std::size_t at, int i) const {
        return stagekit::rgb5a3(word(at, i));
    }
    [[nodiscard]] Color c4(std::size_t at, int i) const { return palette(nibble(at, i)); }
    [[nodiscard]] Color c8(std::size_t at, int i) const { return palette(byte(at, i)); }
    [[nodiscard]] Color c14x2(std::size_t at, int i) const {
        return palette(word(at, i) & 0x3FFFU);
    }
    [[nodiscard]] Color rgba8(std::size_t at, int i) const {
        return {byte(at, i * 2 + 1), byte(at + 32, i * 2), byte(at + 32, i * 2 + 1),
                byte(at, i * 2)};
    }

    [[nodiscard]] Color palette(std::size_t index) const {
        const Reader colors(texture_.palette);
        if (index * 2 + 2 > colors.size()) {
            return {};
        }
        const auto v = colors.at<std::uint16_t>(index * 2);
        switch (static_cast<PaletteFormat>(texture_.paletteFormat())) {
            case PaletteFormat::IA8:
                return gray(static_cast<std::uint8_t>(v), static_cast<std::uint8_t>(v >> 8U));
            case PaletteFormat::RGB565: return stagekit::rgb565(v);
            default: return stagekit::rgb5a3(v);
        }
    }

    void set(int x, int y, const Color& color) {
        if (x < image_.width && y < image_.height) {
            image_.at(x, y) = color;
        }
    }

    template <auto Pixel>
    void decodeTiles() {
        const model::TileSize tile = model::tileSize(texture_.format());
        std::size_t at = 0;
        for (int top = 0; top < image_.height; top += tile.height) {
            for (int left = 0; left < image_.width; left += tile.width, at += tile.bytes) {
                for (int i = 0; i < tile.width * tile.height; ++i) {
                    set(left + i % tile.width, top + i / tile.width, (this->*Pixel)(at, i));
                }
            }
        }
    }

    void decodeCmpr() {
        std::size_t at = 0;
        for (int top = 0; top < image_.height; top += 8) {
            for (int left = 0; left < image_.width; left += 8) {
                for (int tile = 0; tile < 4; ++tile, at += 8) {
                    decodeCmprTile(at, left + tile % 2 * 4, top + tile / 2 * 4);
                }
            }
        }
    }

    void decodeCmprTile(std::size_t at, int left, int top) {
        const auto colors = cmprColors(word(at, 0), word(at, 1));
        const auto bits = in_.at<std::uint32_t>(at + 4);
        for (int i = 0; i < 16; ++i) {
            set(left + i % 4, top + i / 4, colors[bits >> (30 - i * 2) & 3U]);
        }
    }

    const Texture& texture_;
    Reader in_;
    Image image_;
};

}  // namespace

Image::Image(int w, int h, const Color& fill)
    : width(w),
      height(h),
      pixels(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), fill) {}

Image Image::decode(const Texture& texture) {
    return texture.external() ? Image(1, 1, {128, 128, 128, 255}) : Decoder(texture).decode();
}

void Image::paste(const Image& other, int left, int top) {
    for (int y = 0; y < other.height && top + y < height; ++y) {
        for (int x = 0; x < other.width && left + x < width; ++x) {
            at(left + x, top + y) = other.at(x, y);
        }
    }
}

Color Image::average(int left, int top, int right, int bottom) const {
    std::array<std::uint64_t, 4> sum{};
    for (int y = top; y < bottom; ++y) {
        for (int x = left; x < right; ++x) {
            for (std::size_t channel = 0; channel < 4; ++channel) {
                sum[channel] += at(x, y)[channel];
            }
        }
    }
    const auto count =
        static_cast<std::uint64_t>(bottom - top) * static_cast<std::uint64_t>(right - left);
    Color out{};
    for (std::size_t channel = 0; channel < 4; ++channel) {
        out[channel] = static_cast<std::uint8_t>((sum[channel] + count / 2) / count);
    }
    return out;
}

Image Image::scaled(int toWidth, int toHeight) const {
    Image out(toWidth, toHeight);
    const auto edge = [](int step, int from, int to) {
        return static_cast<int>(std::int64_t{step} * from / to);
    };
    for (int y = 0; y < toHeight; ++y) {
        const int top = edge(y, height, toHeight);
        const int bottom = std::max(top + 1, edge(y + 1, height, toHeight));
        for (int x = 0; x < toWidth; ++x) {
            const int left = edge(x, width, toWidth);
            const int right = std::max(left + 1, edge(x + 1, width, toWidth));
            out.at(x, y) = average(left, top, right, bottom);
        }
    }
    return out;
}

}  // namespace stagekit
