#include "stagekit/level/stage_files.hpp"

#include "stagekit/level/room_plan.hpp"
#include "stagekit/level/stage_edits.hpp"
#include "stagekit/level/stage_file.hpp"

namespace stagekit::level {

std::vector<Object> ownObjects(const Scene& scene) {
    std::vector<Object> out;
    for (const auto& [id, object] : scene.objects()) {
        if (object.isOwn()) {
            out.push_back(object);
            if (object.plan) {
                out.back().plan->doorways = doorwaysOf(object, scene);
            }
        }
    }
    return out;
}

StageFiles playFiles(const std::filesystem::path& folder, const std::vector<Object>& objects,
                     StageCache& cache) {
    StageFiles out = exportFiles(buildStage(folder, objects, cache, StageUse::Play));
    addCreatures(folder, objects, cache.creatures, out);
    return out;
}

std::optional<StageFiles> buildClosedStage(const std::filesystem::path& folder, StageCache& cache) {
    const std::vector<Object> models = readOwnObjects(folder);
    Scene scene = makeScene(buildStage(folder, models, cache), models);
    const StageEdits edits = readStageEdits(scene, folder / kStageEditsFile);
    if (!edits.swaps.empty()) {
        return std::nullopt;
    }
    scene.replace(edits.change.before, edits.change.after);
    StageFiles out = playFiles(folder, ownObjects(scene), cache);
    setLayout(out, scene);
    return out;
}

}  // namespace stagekit::level
