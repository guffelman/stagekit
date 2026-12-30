#pragma once

#include <memory>

#include "stagekit/plugin/format.hpp"
#include "stagekit/utility/bytes.hpp"

namespace stagekit {

[[nodiscard]] ModelAsset readGltf(const std::filesystem::path& file,
                                  std::vector<std::string>& lost);
[[nodiscard]] ModelAsset readGltf(Bytes data, const std::string& name,
                                  std::vector<std::string>& lost);
void writeGltf(const ModelAsset& model, const std::filesystem::path& file);
[[nodiscard]] std::shared_ptr<const IFormat> gltfFormat();

}  // namespace stagekit
