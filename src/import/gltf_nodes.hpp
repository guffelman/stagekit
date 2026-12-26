#pragma once

#include "import/gltf_meshes.hpp"

namespace stagekit::importer {

[[nodiscard]] Matrix localMatrix(const Json& node);
[[nodiscard]] std::string stripCopySuffix(std::string name);
[[nodiscard]] std::uint8_t farLevelOf(const std::string& object);
[[nodiscard]] Scene readNodes(const GltfFile& file, Lighting lighting);

}  // namespace stagekit::importer
