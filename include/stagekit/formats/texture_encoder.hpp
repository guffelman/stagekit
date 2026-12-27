#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "stagekit/formats/image.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit {

enum class Wrap : std::uint8_t { Clamp, Repeat, Mirror };

struct Sampling {
    Wrap wrapS = Wrap::Repeat;
    Wrap wrapT = Wrap::Repeat;
    TextureFormat format = TextureFormat::CMPR;
};

[[nodiscard]] std::uint16_t packRgb5a3(const Color& c);
[[nodiscard]] std::array<std::uint8_t, 32> makeHeader(int width, int height, int mipmaps,
                                                      const Sampling& sampling);
[[nodiscard]] Texture encodeTexture(std::string name, const Image& image, const Sampling& sampling);
[[nodiscard]] Texture encodeIcon(const Image& image);

}  // namespace stagekit
