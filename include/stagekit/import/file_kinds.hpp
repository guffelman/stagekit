#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace stagekit {

[[nodiscard]] bool isModelFile(const std::filesystem::path& file);
[[nodiscard]] bool isPictureFile(const std::filesystem::path& file);
[[nodiscard]] std::vector<std::string> modelEndings();
[[nodiscard]] std::vector<std::string> pictureEndings();
[[nodiscard]] std::string modelKinds();
[[nodiscard]] std::string pictureKinds();

}  // namespace stagekit
