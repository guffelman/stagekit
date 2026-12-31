#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/model.hpp"
#include "stagekit/import/gltf_meshes.hpp"

namespace stagekit {

[[nodiscard]] importer::TextureList readTextureList(const std::filesystem::path& list,
                                                    const importer::GltfFile& model);
void addTextureList(Archive& archive, const std::string& file, const Model& model,
                    std::string_view place);

}  // namespace stagekit
