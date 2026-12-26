#pragma once

#include <filesystem>

#include "stagekit/level/scene.hpp"
#include "stagekit/level/scripts.hpp"
#include "stagekit/level/swaps.hpp"

namespace stagekit::level {

inline constexpr std::string_view kStageEditsFile = "stage.json";

struct StageEdits {
    Change change;
    Swaps swaps;
};

void writeStageEdits(const Scene& original, const Scene& scene, const Swaps& swaps,
                     const std::filesystem::path& file);
[[nodiscard]] StageEdits readStageEdits(Scene& scene, const std::filesystem::path& file);
[[nodiscard]] std::vector<ScriptPlace> readScriptPlaces(const std::filesystem::path& file);
[[nodiscard]] Scene withChanges(Scene scene, const std::filesystem::path& folder);
[[nodiscard]] std::map<std::string, Bytes> exportLayouts(const Scene& scene);

}  // namespace stagekit::level
