#pragma once

#include "stagekit/formats/model.hpp"

namespace stagekit::tev {

struct RasterUse {
    bool color = false;
    bool alpha = false;

    RasterUse& operator|=(const RasterUse& other);
};

struct Traced {
    RasterUse use;
    float most = 0;
    std::uint8_t place = 0;
};

struct FinalUse {
    Traced color;
    Traced alpha;
};

[[nodiscard]] FinalUse finalUse(const Material& material);
[[nodiscard]] bool movesTextures(const Material& material);

}  // namespace stagekit::tev
