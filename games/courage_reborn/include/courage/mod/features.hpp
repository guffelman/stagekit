#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/framework/plugin.hpp"

namespace stagekit {

[[nodiscard]] std::optional<std::filesystem::path> findFeature(std::string_view name);
[[nodiscard]] std::vector<std::string> featureNames();
[[nodiscard]] std::vector<Plugin> listFeatures();

}  // namespace stagekit
