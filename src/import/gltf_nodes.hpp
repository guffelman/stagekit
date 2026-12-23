#pragma once

#include "import/gltf_meshes.hpp"

namespace stagekit::importer {

[[nodiscard]] Scene readNodes(const GltfFile& file, Lighting lighting);

}  // namespace stagekit::importer
