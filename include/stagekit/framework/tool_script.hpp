#pragma once

#include <filesystem>
#include <string>

namespace stagekit {

[[nodiscard]] std::string runTool(const std::filesystem::path& script,
                                  const std::string& arguments);

}  // namespace stagekit
