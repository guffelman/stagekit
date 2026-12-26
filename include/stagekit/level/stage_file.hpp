#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "stagekit/level/scene.hpp"
#include "stagekit/level/stage_light.hpp"

namespace stagekit::level {

inline constexpr std::size_t kRoomFile = 1;

[[nodiscard]] bool isCustomStage(const std::filesystem::path& folder);
[[nodiscard]] std::vector<std::string> customStages(const std::filesystem::path& projects);
[[nodiscard]] std::string stageTitle(const std::filesystem::path& folder);
[[nodiscard]] unsigned saveSlot(const std::filesystem::path& folder);
void createStage(const std::filesystem::path& folder, const std::filesystem::path& paints,
                 const StageLight& light);
[[nodiscard]] std::vector<Object> readOwnObjects(const std::filesystem::path& folder);
[[nodiscard]] std::vector<Object> readCreatures(const std::filesystem::path& folder);
[[nodiscard]] std::vector<Object> readAddedModels(const std::filesystem::path& folder,
                                                  const Scene& scene);
void writeAddedModels(const std::filesystem::path& folder, const std::vector<Object>& objects,
                      const Scene& scene);
void writeOwnObjects(const std::filesystem::path& folder, const std::vector<Object>& objects);

}  // namespace stagekit::level
