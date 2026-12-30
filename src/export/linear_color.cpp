#include "export/linear_color.hpp"

#include <cmath>

namespace stagekit {

std::array<float, 4> toLinear(const Color& color) {
    std::array<float, 4> out{};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        const float value = static_cast<float>(color[channel]) / 255;
        out[channel] =
            value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
    }
    out[3] = static_cast<float>(color[3]) / 255;
    return out;
}

}  // namespace stagekit
