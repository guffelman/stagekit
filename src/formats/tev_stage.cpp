#include "stagekit/formats/tev_stage.hpp"

#include "stagekit/formats/material_fields.hpp"

namespace stagekit::tev {

void setStage(Material& out, std::size_t index, const Stage& stage) {
    const auto& [a, b, c, d] = stage.color;
    const auto& [e, f, g, h] = stage.alpha;
    const std::size_t at = index * 2;
    out.values[field::kTevOrder + at] = {stage.coordinate, stage.texture, stage.channel, 0xFF};
    out.values[field::kTevSwap + at] = {stage.swap, 0, 0xFF, 0xFF};
    out.values[field::kTevStage + at] = {0xFF, a, b, c, d, 0, 0, stage.scale, 1, 0,
                                         e,    f, g, h, 0, 0, 0, 1,           0, 0xFF};
}

}  // namespace stagekit::tev
