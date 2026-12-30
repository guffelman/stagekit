#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/framework/mod_info.hpp"

namespace stagekit {

inline constexpr std::string_view kProjectExtension = ".stageforge";
inline constexpr std::string_view kModFolder = "mod";
inline constexpr std::string_view kPlayFolder = "play";

struct ProjectInfo {
    ModInfo mod;
    std::vector<std::string> stages;
    std::string open;
    std::string game;
};

[[nodiscard]] ProjectInfo newProjectInfo(const std::string& name);
[[nodiscard]] ProjectInfo readProjectInfo(const std::filesystem::path& file);
void writeProjectInfo(const std::filesystem::path& file, const ProjectInfo& info);

}  // namespace stagekit
