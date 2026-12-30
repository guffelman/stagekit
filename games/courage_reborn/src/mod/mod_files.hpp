#pragma once

#include <filesystem>
#include <string>

#include "courage/mod/mod.hpp"

namespace stagekit::courage {

void writeMod(const Mod& mod, const std::filesystem::path& folder);

}  // namespace stagekit::courage
