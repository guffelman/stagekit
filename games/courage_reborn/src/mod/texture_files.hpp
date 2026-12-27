#pragma once

#include <filesystem>

#include "courage/mod/mod.hpp"

namespace stagekit::courage {

void writeTextures(const Mod& mod, const std::filesystem::path& folder);

}  // namespace stagekit::courage
