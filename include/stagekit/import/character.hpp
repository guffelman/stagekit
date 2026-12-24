#pragma once

#include <filesystem>

#include "stagekit/formats/model.hpp"

namespace stagekit {

[[nodiscard]] Model readCharacter(const std::filesystem::path& path, const Model& original);

}  // namespace stagekit
