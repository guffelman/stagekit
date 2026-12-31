#pragma once

#include "courage/import/scene.hpp"
#include "stagekit/import/gltf_meshes.hpp"

namespace stagekit::importer {

[[nodiscard]] Scene readNodes(const GltfFile& file, Lighting lighting, TextureList list);

}  // namespace stagekit::importer
