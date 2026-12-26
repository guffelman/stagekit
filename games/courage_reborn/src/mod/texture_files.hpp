#pragma once

#include <filesystem>

#include "stagekit/framework/mod.hpp"

namespace stagekit::courage {

void writeTextures(const Mod& mod, const std::filesystem::path& folder);

}  // namespace stagekit::courage
