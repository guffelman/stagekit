#pragma once

#include <filesystem>
#include <string>

#include "stagekit/framework/mod.hpp"

namespace stagekit::courage {

void writeMod(const Mod& mod, const std::filesystem::path& folder);

}  // namespace stagekit::courage
