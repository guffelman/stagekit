#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "stagekit/level/creature_files.hpp"
#include "stagekit/level/custom_model.hpp"
#include "stagekit/level/scene.hpp"
#include "stagekit/level/sky_files.hpp"
#include "stagekit/stage/stage.hpp"
#include "stagekit/stage/water.hpp"
#include "stagekit/utility/file_time.hpp"

namespace stagekit::level {

using FileTimes = std::map<std::filesystem::path, FileTime>;
using StageFiles = std::map<std::string, Bytes>;

struct PlacedWater {
    Vec3 position;
    WaterDepth depth;
};

struct CustomStage {
    Stage stage;
    CustomModels models;
    std::vector<std::string> problems;
    std::shared_ptr<const SkyFiles> sky;
    FileTimes times;
    std::vector<PlacedWater> waters;

    [[nodiscard]] const Collision& collision() const;
};

struct StageCache {
    ModelCache models;
    SkyCache skies;
    CreatureCache creatures;
};

void placeModel(const CustomModel& model, const Object& object, Room& room);
[[nodiscard]] FileTimes modelTimes(const std::filesystem::path& folder,
                                   const std::vector<Object>& objects);
enum class StageUse { Edit, Play };

[[nodiscard]] CustomStage buildStage(const std::filesystem::path& folder,
                                     const std::vector<Object>& objects, StageCache& cache,
                                     StageUse use = StageUse::Edit);
[[nodiscard]] Scene makeScene(const CustomStage& custom, const std::vector<Object>& objects);
[[nodiscard]] StageFiles exportFiles(const CustomStage& custom);
void setLayout(StageFiles& files, const Scene& scene);

}  // namespace stagekit::level
