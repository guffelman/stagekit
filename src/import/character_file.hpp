#pragma once

#include <filesystem>

#include "stagekit/formats/model.hpp"

namespace stagekit::importer {

[[nodiscard]] Model readSkinned(const std::filesystem::path& path, const Model& original);

}  // namespace stagekit::importer
