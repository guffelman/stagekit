#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "courage/import/scene.hpp"
#include "courage/level/model_use.hpp"
#include "courage/level/scene.hpp"
#include "stagekit/import/file_time.hpp"

namespace stagekit::level {

struct CustomModel {
    stagekit::Scene scene;
    std::string key;
    Collision shape;
    Collision solid;

    [[nodiscard]] Collision collision(ModelUse use) const;
};

[[nodiscard]] std::vector<Lamp> lampsOf(const CustomModel& model, const Object& object);
[[nodiscard]] stagekit::Scene sceneOf(Model model);

inline constexpr std::string_view kModelPrefix = "model:";

[[nodiscard]] std::string modelKey(const std::string& model);
[[nodiscard]] std::string modelKey(const Object& object);

using CustomModels = std::map<std::string, std::shared_ptr<const CustomModel>>;

using ModelTimes = std::pair<std::filesystem::file_time_type, FileTime>;

class ModelCache {
public:
    [[nodiscard]] std::shared_ptr<const CustomModel> load(const std::filesystem::path& folder,
                                                          const Object& object);
    [[nodiscard]] std::shared_ptr<const CustomModel> load(const std::filesystem::path& file,
                                                          const std::string& model);

private:
    struct Entry {
        ModelTimes changed;
        std::shared_ptr<const CustomModel> model;
    };

    struct Paints {
        std::filesystem::path file;
        ModelTimes changed;
        std::shared_ptr<const Look> look;
    };
    struct RoomEntry {
        ModelTimes changed;
        std::string looks;
        Vec3 scale;
        RoomPlan plan;
        std::shared_ptr<const CustomModel> model;
    };
    struct LandEntry {
        std::shared_ptr<const Land> land;
        std::shared_ptr<const Look> paints;
        std::shared_ptr<const CustomModel> model;
    };

    [[nodiscard]] std::shared_ptr<const CustomModel> loadFile(const std::filesystem::path& file,
                                                              const std::string& model);
    [[nodiscard]] std::shared_ptr<const Look> paints(const std::filesystem::path& file);
    [[nodiscard]] std::shared_ptr<const CustomModel> loadLand(const std::filesystem::path& folder,
                                                              const Object& object);
    [[nodiscard]] std::shared_ptr<const CustomModel> loadRoom(const std::filesystem::path& folder,
                                                              const Object& object);

    std::mutex mutex_;
    std::map<std::pair<std::filesystem::path, std::string>, Entry> entries_;
    std::map<std::string, RoomEntry> rooms_;
    std::map<std::string, LandEntry> lands_;
    Paints paints_;
};

}  // namespace stagekit::level
