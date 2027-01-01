#pragma once

#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include "stagekit/formats/animation.hpp"

namespace stagekit {

[[nodiscard]] std::vector<std::string> motionNames(const std::filesystem::path& file);
[[nodiscard]] std::set<std::string> cyclicMotions(const std::filesystem::path& file);
[[nodiscard]] JointAnimation readMotion(const std::filesystem::path& file, const Skeleton& skeleton,
                                        bool loops, const std::string& name = {});

}  // namespace stagekit
