#include "stagekit/formats/texture_encoder.hpp"

#include <algorithm>
#include <bit>

#include "formats/blend.hpp"
#include "stagekit/utility/parallel.hpp"

namespace stagekit {
namespace {

constexpr int kMaxSize = 1024;
constexpr int kMinMipSize = 8;
constexpr int kMinOpaque = 128;
constexpr std::uint8_t kLinear = 1;
constexpr std::uint8_t kLinearMipLinear = 5;

int nearestPowerOfTwo(int size) {
    const auto up = static_cast<int>(std::bit_ceil(static_cast<unsigned>(size)));
    const int down = up / 2;
    return std::min(kMaxSize, up - size > size - down ? down : up);
}

Color average(const Image& image, int left, int top, int right, int bottom) {
    std::array<std::uint64_t, 3> sum{};
    std::uint64_t alpha = 0;
    std::uint64_t total = 0;
    std::uint64_t count = 0;
    for (int y = top; y < bottom; ++y) {
        for (int x = left; x < right; ++x) {
            const Color& pixel = image.at(x, y);
            const std::uint64_t weight = pixel[3] + 1U;
            for (std::size_t channel = 0; channel < 3; ++channel) {
                sum[channel] += pixel[channel] * weight;
            }
            total += weight;
            alpha += pixel[3];
            ++count;
        }
    }
    Color out{};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        out[channel] = static_cast<std::uint8_t>((sum[channel] + total / 2) / total);
    }
    out[3] = static_cast<std::uint8_t>((alpha + count / 2) / count);
    return out;
}

Image resized(const Image& image, int width, int height) {
    if (image.width == width && image.height == height) {
        return image;
    }
    Image out(width, height);
    for (int y = 0; y < height; ++y) {
        const int top = y * image.height / height;
        const int bottom = std::max(top + 1, (y + 1) * image.height / height);
        for (int x = 0; x < width; ++x) {
            const int left = x * image.width / width;
            const int right = std::max(left + 1, (x + 1) * image.width / width);
            out.at(x, y) = average(image, left, top, right, bottom);
        }
    }
    return out;
}

unsigned scaled(std::uint8_t value, unsigned max) { return (value * max + 127U) / 255U; }

std::uint16_t pack565(const Color& c) {
    return static_cast<std::uint16_t>(scaled(c[0], 31) << 11U | scaled(c[1], 63) << 5U |
                                      scaled(c[2], 31));
}

Color unpack565(std::uint16_t value) {
    const unsigned r = value >> 11U;
    const unsigned g = (value >> 5U) & 0x3FU;
    const unsigned b = value & 0x1FU;
    return {static_cast<std::uint8_t>(r << 3U | r >> 2U),
            static_cast<std::uint8_t>(g << 2U | g >> 4U),
            static_cast<std::uint8_t>(b << 3U | b >> 2U), 255};
}

int distance(const Color& a, const Color& b) {
    int total = 0;
    for (std::size_t channel = 0; channel < 3; ++channel) {
        const int difference = int{a[channel]} - int{b[channel]};
        total += difference * difference;
    }
    return total;
}

using Tile = std::array<Color, 16>;

const Color& clampedAt(const Image& image, int x, int y) {
    return image.at(std::min(x, image.width - 1), std::min(y, image.height - 1));
}

Tile tileAt(const Image& image, int left, int top) {
    Tile tile;
    for (int index = 0; index < 16; ++index) {
        tile[static_cast<std::size_t>(index)] = clampedAt(image, left + index % 4, top + index / 4);
    }
    return tile;
}

std::pair<Color, Color> endpoints(const Tile& tile) {
    std::pair<Color, Color> best{};
    int widest = -1;
    for (auto a = tile.begin(); a != tile.end(); ++a) {
        if ((*a)[3] < kMinOpaque) {
            continue;
        }
        for (auto b = a; b != tile.end(); ++b) {
            const int apart = distance(*a, *b);
            if ((*b)[3] >= kMinOpaque && apart > widest) {
                widest = apart;
                best = {*a, *b};
            }
        }
    }
    return best;
}

void encodeCmprTile(const Tile& tile, Writer& out) {
    const bool holes = std::ranges::any_of(tile, [](const Color& c) { return c[3] < kMinOpaque; });
    const auto [from, to] = endpoints(tile);
    std::uint16_t first = pack565(from);
    std::uint16_t second = pack565(to);
    if (holes == (first > second)) {
        std::swap(first, second);
    }
    const Color a = unpack565(first);
    const Color b = unpack565(second);
    const Color middle = blend(a, b, 1, 1);
    const std::array<Color, 4> palette =
        first > second ? std::array{a, b, blend(a, b, 5, 3), blend(a, b, 3, 5)}
                       : std::array{a, b, middle, middle};
    out.put<std::uint16_t>(first);
    out.put<std::uint16_t>(second);
    std::uint32_t bits = 0;
    for (const Color& pixel : tile) {
        std::uint32_t pick = 3;
        if (pixel[3] >= kMinOpaque) {
            const auto closest = std::ranges::min_element(
                palette, {}, [&](const Color& color) { return distance(color, pixel); });
            pick = static_cast<std::uint32_t>(closest - palette.begin());
        }
        bits = bits << 2U | pick;
    }
    out.put<std::uint32_t>(bits);
}

void encodeCmpr(const Image& image, Writer& out) {
    std::vector<Bytes> rows(static_cast<std::size_t>((image.height + 7) / 8));
    forEachInParallel(rows.size(), [&](std::size_t row) {
        const int y = static_cast<int>(row) * 8;
        Writer line;
        for (int x = 0; x < image.width; x += 8) {
            for (int tile = 0; tile < 4; ++tile) {
                encodeCmprTile(tileAt(image, x + tile % 2 * 4, y + tile / 2 * 4), line);
            }
        }
        rows[row] = line.take();
    });
    for (const Bytes& row : rows) {
        out.putBytes(row);
    }
}

std::uint16_t packIa8(const Color& c) { return static_cast<std::uint16_t>(c[3] << 8U | c[0]); }

void encodeRgba8(const Image& image, Writer& out) {
    for (int y = 0; y < image.height; y += 4) {
        for (int x = 0; x < image.width; x += 4) {
            const Tile tile = tileAt(image, x, y);
            for (const Color& pixel : tile) {
                out.put<std::uint8_t>(pixel[3]);
                out.put<std::uint8_t>(pixel[0]);
            }
            for (const Color& pixel : tile) {
                out.put<std::uint8_t>(pixel[1]);
                out.put<std::uint8_t>(pixel[2]);
            }
        }
    }
}

using PackPixel = std::uint16_t (*)(const Color&);

void encodePixels(const Image& image, PackPixel pack, Writer& out) {
    for (int y = 0; y < image.height; y += 4) {
        for (int x = 0; x < image.width; x += 4) {
            for (const Color& pixel : tileAt(image, x, y)) {
                out.put<std::uint16_t>(pack(pixel));
            }
        }
    }
}

std::uint8_t brightness(const Color& c) {
    return static_cast<std::uint8_t>((c[0] + c[1] + c[2]) / 3);
}

std::uint8_t packIa4(const Color& c) {
    return static_cast<std::uint8_t>(scaled(c[3], 15) << 4U | scaled(brightness(c), 15));
}

void encodeBytes(const Image& image, std::uint8_t (*pack)(const Color&), Writer& out) {
    for (int y = 0; y < image.height; y += 4) {
        for (int x = 0; x < image.width; x += 8) {
            for (int index = 0; index < 32; ++index) {
                out.put<std::uint8_t>(pack(clampedAt(image, x + index % 8, y + index / 8)));
            }
        }
    }
}

void encodeI4(const Image& image, Writer& out) {
    const auto level = [&](int x, int y) { return scaled(brightness(clampedAt(image, x, y)), 15); };
    for (int y = 0; y < image.height; y += 8) {
        for (int x = 0; x < image.width; x += 8) {
            for (int index = 0; index < 64; index += 2) {
                const int row = y + index / 8;
                const int column = x + index % 8;
                out.put<std::uint8_t>(level(column, row) << 4U | level(column + 1, row));
            }
        }
    }
}

void encode(const Image& image, TextureFormat format, Writer& out) {
    switch (format) {
        case TextureFormat::I4: encodeI4(image, out); return;
        case TextureFormat::I8: encodeBytes(image, brightness, out); return;
        case TextureFormat::IA4: encodeBytes(image, packIa4, out); return;
        case TextureFormat::CMPR: encodeCmpr(image, out); return;
        case TextureFormat::RGB5A3: encodePixels(image, packRgb5a3, out); return;
        case TextureFormat::IA8: encodePixels(image, packIa8, out); return;
        case TextureFormat::RGBA8: encodeRgba8(image, out); return;
        default: fail("textures cannot be written in format {}", static_cast<int>(format));
    }
}

bool hasSoftAlpha(const Image& image) {
    return std::ranges::any_of(image.pixels, [](const Color& c) { return c[3] > 8 && c[3] < 247; });
}

TextureFormat formatFor(TextureFormat before, const Image& image) {
    switch (before) {
        case TextureFormat::I4:
        case TextureFormat::I8:
        case TextureFormat::IA4:
        case TextureFormat::IA8:
        case TextureFormat::RGB5A3:
        case TextureFormat::RGBA8: return before;
        default: return hasSoftAlpha(image) ? TextureFormat::RGB5A3 : TextureFormat::CMPR;
    }
}

}  // namespace

std::uint16_t packRgb5a3(const Color& c) {
    const unsigned alpha = scaled(c[3], 7);
    if (alpha == 7) {
        return static_cast<std::uint16_t>(0x8000U | scaled(c[0], 31) << 10U |
                                          scaled(c[1], 31) << 5U | scaled(c[2], 31));
    }
    return static_cast<std::uint16_t>(alpha << 12U | scaled(c[0], 15) << 8U |
                                      scaled(c[1], 15) << 4U | scaled(c[2], 15));
}

std::array<std::uint8_t, 32> makeHeader(int width, int height, int mipmaps,
                                        const Sampling& sampling) {
    Writer header;
    header.put(sampling.format);
    header.fill(1);
    header.put<std::uint16_t>(width);
    header.put<std::uint16_t>(height);
    header.put(sampling.wrapS);
    header.put(sampling.wrapT);
    header.fill(8);
    header.put<std::uint8_t>(mipmaps > 1 ? 1 : 0);
    header.fill(3);
    header.put<std::uint8_t>(mipmaps > 1 ? kLinearMipLinear : kLinear);
    header.put<std::uint8_t>(kLinear);
    header.fill(1);
    header.put<std::uint8_t>((mipmaps - 1) * 8);
    header.put<std::uint8_t>(mipmaps);
    std::array<std::uint8_t, 32> out{};
    std::ranges::copy(header.view(), out.begin());
    return out;
}

Texture encodeTexture(std::string name, const Image& image, const Sampling& sampling) {
    if (image.width < 1 || image.height < 1) {
        fail("image {} is empty", name);
    }
    Image level = resized(image, nearestPowerOfTwo(image.width), nearestPowerOfTwo(image.height));
    const int width = level.width;
    const int height = level.height;
    Writer pixels;
    int mipmaps = 0;
    for (;;) {
        encode(level, sampling.format, pixels);
        ++mipmaps;
        if (std::min(level.width, level.height) <= kMinMipSize) {
            break;
        }
        level = resized(level, level.width / 2, level.height / 2);
    }
    Texture out;
    out.name = std::move(name);
    out.header = makeHeader(width, height, mipmaps, sampling);
    out.image = pixels.take();
    return out;
}

Texture repainted(const Texture& texture, const Image& image) {
    return encodeTexture(texture.name, image,
                         {static_cast<Wrap>(texture.wrapS()), static_cast<Wrap>(texture.wrapT()),
                          formatFor(texture.format(), image)});
}

}  // namespace stagekit
