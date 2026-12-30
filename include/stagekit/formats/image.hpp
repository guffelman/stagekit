#pragma once

#include <filesystem>
#include <vector>

#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/vertex.hpp"

namespace stagekit {

struct Texture;

inline constexpr std::uint8_t kAlphaCutoff = 96;

enum class PngFormat { Rgb, Rgba };

struct Image {
    int width = 0;
    int height = 0;
    std::vector<Color> pixels;

    Image() = default;
    Image(int w, int h, const Color& fill = {0, 0, 0, 255});

    [[nodiscard]] static Image decode(const Texture& texture);
    [[nodiscard]] static Image read(const std::filesystem::path& path);
    [[nodiscard]] const Color& at(int x, int y) const { return pixels[indexOf(x, y)]; }
    Color& at(int x, int y) { return pixels[indexOf(x, y)]; }
    void paste(const Image& other, int left, int top);
    [[nodiscard]] Image scaled(int toWidth, int toHeight) const;
    [[nodiscard]] Bytes png(PngFormat format) const;
    void savePng(const std::filesystem::path& path) const;

private:
    [[nodiscard]] Color average(int left, int top, int right, int bottom) const;
    [[nodiscard]] std::size_t indexOf(int x, int y) const {
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
               static_cast<std::size_t>(x);
    }
};

[[nodiscard]] Texture repainted(const Texture& texture, const Image& image);

}  // namespace stagekit
