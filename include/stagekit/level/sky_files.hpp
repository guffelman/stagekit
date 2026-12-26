#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>

#include "stagekit/formats/archive.hpp"
#include "stagekit/game/game_data.hpp"
#include "stagekit/level/scene.hpp"
#include "stagekit/level/stage_light.hpp"

namespace stagekit::level {

inline constexpr std::string_view kSkies = "sky";

using SkyFiles = Archive::Folders;

[[nodiscard]] bool hasSky(const Archive& archive);
[[nodiscard]] Archive packSky(const SkyFiles& files);
[[nodiscard]] std::set<unsigned> outdoorRooms(const Scene& scene);
[[nodiscard]] StageLight takeSky(GameData& game, const std::string& stage,
                                 const std::filesystem::path& project);

class SkyCache {
public:
    [[nodiscard]] std::shared_ptr<const SkyFiles> load(const std::filesystem::path& project,
                                                       const std::string& name);

private:
    std::mutex mutex_;
    std::map<std::filesystem::path, std::shared_ptr<const SkyFiles>> skies_;
};

}  // namespace stagekit::level
