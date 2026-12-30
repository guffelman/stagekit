#pragma once

#include <filesystem>
#include <string>

#include "stagekit/framework/script_modules.hpp"

namespace stagekit {

[[nodiscard]] std::string runTool(const std::filesystem::path& script, const std::string& arguments,
                                  ReadModule read = {});
[[nodiscard]] std::string inspectScript(const std::string& script, const std::string& inspector,
                                        const ReadModule& read);

}  // namespace stagekit
