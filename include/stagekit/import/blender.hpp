#pragma once

#include <filesystem>
#include <string>

namespace stagekit {

[[nodiscard]] std::string blenderProgram();
void exportBlend(const std::filesystem::path& blend, const std::filesystem::path& target);
void exportMotion(const std::filesystem::path& blend, const std::filesystem::path& target);
void importMotion(const std::filesystem::path& source, const std::filesystem::path& target);
void makeBlend(const std::filesystem::path& character, const std::filesystem::path& target);

}  // namespace stagekit
