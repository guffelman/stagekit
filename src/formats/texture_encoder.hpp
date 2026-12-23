#pragma once

#include <string>

#include "stagekit/formats/image.hpp"

namespace stagekit {

enum class Wrap : std::uint8_t { Clamp, Repeat, Mirror };

struct Sampling {
    Wrap wrapS = Wrap::Repeat;
    Wrap wrapT = Wrap::Repeat;
    TextureFormat format = TextureFormat::CMPR;
};

[[nodiscard]] Texture encodeTexture(std::string name, const Image& image, const Sampling& sampling);

}  // namespace stagekit
