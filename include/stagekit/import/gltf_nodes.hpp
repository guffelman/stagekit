#pragma once

#include <cstdint>
#include <string>

#include "stagekit/import/gltf_file.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit::importer {

[[nodiscard]] std::vector<std::string> readNotes(const GltfFile& file);
[[nodiscard]] Matrix localMatrix(const Json& node);
[[nodiscard]] std::string stripCopySuffix(std::string name);
[[nodiscard]] std::uint8_t farLevelOf(const std::string& object);
[[nodiscard]] bool isSolidName(const std::string& object);

}  // namespace stagekit::importer
