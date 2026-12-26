#pragma once

#include <filesystem>

#include "courage/level/scene.hpp"
#include "courage/level/swaps.hpp"
#include "stagekit/framework/mod.hpp"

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
