#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "courage/level/creature_files.hpp"
#include "courage/level/custom_model.hpp"
#include "courage/level/scene.hpp"
#include "courage/level/sky_files.hpp"
#include "courage/stage/stage.hpp"
#include "courage/stage/water.hpp"
#include "stagekit/import/file_time.hpp"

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
    std::set<std::string> notes;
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

void addNotes(const CustomModel& model, const Object& object, std::set<std::string>& out);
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
