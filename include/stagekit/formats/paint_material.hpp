#pragma once

#include "stagekit/formats/model.hpp"

namespace stagekit {

enum class PaintedAlpha { Fades, TurnsSeeThrough, MixesPictures, Unused };

struct PaintWish {
    bool color = false;
    bool alpha = false;
    bool surfaceMoves = false;
    bool joinsWarp = false;
};

struct PaintSets {
    std::size_t color = 0;
    std::size_t alpha = 0;
};

[[nodiscard]] PaintedAlpha paintedAlpha(const Material& material);
PaintSets takePaint(Model& model, std::size_t material, const PaintWish& wish);

}  // namespace stagekit
