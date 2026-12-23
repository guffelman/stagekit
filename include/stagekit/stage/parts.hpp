#pragma once

#include <span>
#include <string>
#include <vector>

#include "stagekit/formats/model.hpp"

namespace stagekit::shapes {

struct Part {
    std::size_t mesh;
    std::vector<std::size_t> triangles;
    Bounds bounds;
};

struct PartFilter {
    Vec3 center;
    float radius = 0;
    float maxSize = 0;
    std::vector<std::string> materials;
};

[[nodiscard]] std::vector<Part> parts(const Model& model);
[[nodiscard]] Model take(const Model& model, std::span<const Part> chosen);
[[nodiscard]] Model extract(const Model& model, const PartFilter& filter);
[[nodiscard]] Model cropped(const Model& model, const Bounds& box,
                            const std::vector<std::string>& materials = {});

}  // namespace stagekit::shapes
