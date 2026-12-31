#pragma once

#include <string>

#include "courage/mod/mod.hpp"

namespace stagekit::courage {

[[nodiscard]] std::string mainScript(const Mod& mod, const std::string& sharedTextures);

}  // namespace stagekit::courage
