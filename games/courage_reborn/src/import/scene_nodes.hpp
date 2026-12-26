#pragma once

#include "courage/import/scene.hpp"
#include "stagekit/import/gltf_file.hpp"

namespace stagekit::importer {

[[nodiscard]] Scene readNodes(const GltfFile& file, Lighting lighting);

}  // namespace stagekit::importer
