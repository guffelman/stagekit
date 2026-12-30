#pragma once

#include <filesystem>
#include <map>
#include <string>

namespace stagekit::courage {

using Environment = std::map<std::string, std::string>;

[[nodiscard]] std::filesystem::path homeFolder();
[[nodiscard]] std::filesystem::path userData();
[[nodiscard]] std::filesystem::path dataIn(const std::filesystem::path& home);
[[nodiscard]] std::filesystem::path userSettings(const std::filesystem::path& program);
[[nodiscard]] std::filesystem::path settingsIn(const std::filesystem::path& home);
[[nodiscard]] std::filesystem::path ownProgram(const std::filesystem::path& program,
                                               const std::filesystem::path& home);
[[nodiscard]] Environment gameEnvironment(const std::filesystem::path& home);

}  // namespace stagekit::courage
