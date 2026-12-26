#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/framework/mod.hpp"

namespace stagekit::level {

inline constexpr std::string_view kProjectExtension = ".stageforge";

struct ProjectInfo {
    ModInfo mod;
    std::vector<std::string> stages;
    std::string open;
};

[[nodiscard]] ProjectInfo newProjectInfo(const std::string& name);
[[nodiscard]] ProjectInfo readProjectInfo(const std::filesystem::path& file);
void writeProjectInfo(const std::filesystem::path& file, const ProjectInfo& info);

}  // namespace stagekit::level
