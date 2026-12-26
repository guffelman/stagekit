#include <algorithm>
#include <iterator>
#include <span>
#include <vector>

#include "stagekit/formats/texture_encoder.hpp"
#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kColors = 256;
constexpr std::size_t kColorsAt = 0x0A;
constexpr std::uint8_t kSoftEdges = 2;
constexpr std::uint8_t kPaletteRgb5a3 = 2;
constexpr int kTileWidth = 8;
constexpr int kTileHeight = 4;

struct Spread {
    std::size_t channel = 0;
    int width = 0;
};

Spread spreadOf(std::span<const Color> group) {
    Spread widest;
    for (std::size_t channel = 0; channel < 4; ++channel) {
        const auto [low, high] =
            std::ranges::minmax(group, {}, [channel](const Color& c) { return c[channel]; });
        if (const int width = high[channel] - low[channel]; width > widest.width) {
            widest = {channel, width};
        }
    }
    return widest;
}

Color average(std::span<const Color> group) {
    Color out{};
    for (std::size_t channel = 0; channel < out.size(); ++channel) {
        std::size_t total = 0;
        for (const Color& pixel : group) {
            total += pixel[channel];
        }
        out[channel] = static_cast<std::uint8_t>(total / group.size());
    }
    return out;
}

std::vector<Color> paletteOf(std::vector<Color> pixels) {
    std::vector<std::span<Color>> groups{pixels};
    while (groups.size() < kColors) {
        const auto widest = std::ranges::max_element(
            groups, {}, [](std::span<const Color> group) { return spreadOf(group).width; });
        const auto [channel, width] = spreadOf(*widest);
        if (width == 0) {
            break;
        }
        const std::span<Color> group = *widest;
        std::ranges::sort(group, {}, [channel](const Color& c) { return c[channel]; });
        *widest = group.first(group.size() / 2);
        groups.push_back(group.subspan(group.size() / 2));
    }
    std::vector<Color> out;
    std::ranges::transform(groups, std::back_inserter(out), average);
    return out;
}

int distance(const Color& a, const Color& b) {
    int total = 0;
    for (std::size_t channel = 0; channel < a.size(); ++channel) {
        const int difference = int{a[channel]} - int{b[channel]};
        total += difference * difference;
    }
    return total;
}

std::uint8_t nearest(const std::vector<Color>& palette, const Color& pixel) {
    const auto found =
        std::ranges::min_element(palette, {}, [&](const Color& c) { return distance(c, pixel); });
    return static_cast<std::uint8_t>(found - palette.begin());
}

}  // namespace

Texture encodeIcon(const Image& image) {
    if (image.width % kTileWidth != 0 || image.height % kTileHeight != 0) {
        fail("a picture of {} by {} cannot be an icon", image.width, image.height);
    }
    const std::vector<Color> palette = paletteOf(image.pixels);
    Writer pixels;
    for (int top = 0; top < image.height; top += kTileHeight) {
        for (int left = 0; left < image.width; left += kTileWidth) {
            for (int index = 0; index < kTileWidth * kTileHeight; ++index) {
                pixels.put<std::uint8_t>(nearest(
                    palette, image.at(left + index % kTileWidth, top + index / kTileWidth)));
            }
        }
    }
    Writer colors;
    for (const Color& color : palette) {
        colors.put<std::uint16_t>(packRgb5a3(color));
    }
    Texture out;
    out.header =
        makeHeader(image.width, image.height, 1, {Wrap::Clamp, Wrap::Clamp, TextureFormat::C8});
    out.header[1] = kSoftEdges;
    out.header[8] = 1;
    out.header[9] = kPaletteRgb5a3;
    out.header[kColorsAt] = static_cast<std::uint8_t>(palette.size() >> 8U);
    out.header[kColorsAt + 1] = static_cast<std::uint8_t>(palette.size());
    out.image = pixels.take();
    out.palette = colors.take();
    return out;
}

}  // namespace stagekit
