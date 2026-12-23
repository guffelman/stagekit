#pragma once

#include "stagekit/formats/image.hpp"

namespace stagekit {

[[nodiscard]] inline Color blend(const Color& a, const Color& b, int partA, int partB) {
    Color out{0, 0, 0, 255};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        out[channel] =
            static_cast<std::uint8_t>((a[channel] * partA + b[channel] * partB) / (partA + partB));
    }
    return out;
}

}  // namespace stagekit
