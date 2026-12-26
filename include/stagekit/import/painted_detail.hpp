#pragma once

#include <optional>

#include "stagekit/formats/image.hpp"

namespace stagekit::importer {

struct SurfaceDetail {
    std::optional<Image> normals;
    std::optional<Image> crevices;
    std::optional<Image> gloss;
    float bumps = 1;
    float depth = 1;
    float roughness = 1;
    float metal = 0;

    [[nodiscard]] bool empty() const { return !normals && !crevices && !gloss; }
};

[[nodiscard]] Image paintDetail(const std::optional<Image>& color, SurfaceDetail detail);

}  // namespace stagekit::importer
