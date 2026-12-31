#pragma once

#include <array>
#include <string>
#include <vector>

#include "stagekit/import/gltf_file.hpp"

namespace stagekit::importer {

struct Influence {
    std::array<std::uint16_t, 4> joints{};
    std::array<float, 4> amounts{1, 0, 0, 0};
};

struct UvPlace {
    std::string name = "TEXCOORD_0";
    Vec2 offset{0, 0};
    Vec2 scale{1, 1};
    float rotation = 0;

    [[nodiscard]] Vec2 moved(const Vec4& uv) const;
};

[[nodiscard]] UvPlace uvPlaceOf(const Json& reference);
[[nodiscard]] bool shareUvs(const Json& one, const Json& other);
[[nodiscard]] std::vector<float> shapeAmounts(const Json& node, const Json& mesh);
void addShapeKeys(const GltfFile& file, std::vector<Vertex>& vertices, const Json& primitive,
                  const std::vector<float>& amounts);
[[nodiscard]] std::vector<std::size_t> cornersOf(const GltfFile& file, const Json& primitive,
                                                 std::size_t count);
[[nodiscard]] std::vector<Influence> readInfluences(const GltfFile& file, const Json& attributes,
                                                    std::size_t count);

}  // namespace stagekit::importer
