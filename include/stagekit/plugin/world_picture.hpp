#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

enum class PictureFormat { Rgba8, Bc1, Bc3, Bc4, Bc5, Bc7 };

enum class PictureChannel : std::uint8_t { Red, Green, Blue, Alpha, Zero, One };

struct PictureWish {
    int mostPixels = 0;
    bool packed = false;
};

struct WorldPicture {
    PictureFormat format = PictureFormat::Rgba8;
    int width = 0;
    int height = 0;
    std::array<PictureChannel, 4> channels{PictureChannel::Red, PictureChannel::Green,
                                           PictureChannel::Blue, PictureChannel::Alpha};
    std::vector<Bytes> levels;
};

}  // namespace stagekit
