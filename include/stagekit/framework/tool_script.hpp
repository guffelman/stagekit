#pragma once

#include <filesystem>
#include <string>

#include "stagekit/framework/script_modules.hpp"

namespace stagekit {

[[nodiscard]] std::string runTool(const std::filesystem::path& script, const std::string& arguments,
                                  ReadModule read = {});

}  // namespace stagekit
