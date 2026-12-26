#pragma once

#include <filesystem>
#include <string>

namespace stagekit {

[[nodiscard]] bool isModelFile(const std::filesystem::path& file);
[[nodiscard]] bool isPictureFile(const std::filesystem::path& file);
[[nodiscard]] std::string modelKinds();
[[nodiscard]] std::string pictureKinds();

}  // namespace stagekit
