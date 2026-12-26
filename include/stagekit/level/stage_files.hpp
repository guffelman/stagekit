#pragma once

#include <filesystem>
#include <optional>
#include <vector>

#include "stagekit/level/custom_stage.hpp"

namespace stagekit::level {

[[nodiscard]] std::vector<Object> ownObjects(const Scene& scene);
[[nodiscard]] StageFiles playFiles(const std::filesystem::path& folder,
                                   const std::vector<Object>& objects, StageCache& cache);
[[nodiscard]] std::optional<StageFiles> buildClosedStage(const std::filesystem::path& folder,
                                                         StageCache& cache);

}  // namespace stagekit::level
