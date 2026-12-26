#pragma once

#include <vector>

#include "stage/lightmap.hpp"

namespace stagekit {

struct TexelLight {
    Vec3 direct;
    Vec3 bounced;
    bool isBuried = false;
    bool hasBounce = true;
};

[[nodiscard]] std::vector<Vec3> smoothed(const FlatPart& part, const std::vector<Texel>& texels,
                                         const std::vector<TexelLight>& lights);

}  // namespace stagekit
