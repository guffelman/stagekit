#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace stagekit {

[[nodiscard]] std::string localPath(std::string path);
[[nodiscard]] std::string projectPath(std::string path);
[[nodiscard]] std::string lowerExtension(const std::filesystem::path& file);
[[nodiscard]] std::string plainName(std::string_view title, std::string_view fallback);

}  // namespace stagekit
