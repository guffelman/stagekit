#include "courage/level/sky_files.hpp"

#include <algorithm>
#include <array>

#include "courage/level/game_stage.hpp"
#include "courage/stage/daylight.hpp"
#include "courage/stage/light_records.hpp"
#include "courage/stage/plain_sky.hpp"
#include "game/links.hpp"
#include "stagekit/formats/animation.hpp"
#include "stagekit/formats/model.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::level {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kDome = "vrbox_sora.bmd";
constexpr std::array<std::string_view, 3> kParts{kDome, "vrbox_kasumim.bmd", "vrbox_kumo.bmd"};
constexpr std::string_view kSun = "vrbox_sun.bmd";

SkyFiles readFiles(const fs::path& folder) {
    SkyFiles out;
    for (const auto& entry : fs::recursive_directory_iterator(folder)) {
        const fs::path& file = entry.path();
        if (entry.is_regular_file() && !file.filename().string().starts_with('.')) {
            out[file.parent_path().filename().string()].emplace(file.filename().string(),
                                                                readFile(file));
        }
    }
    return out;
}

void checkSky(const SkyFiles& files) {
    const Archive archive = packSky(files);
    for (const std::string_view part : kParts) {
        (void)Model::read(archive.get(part));
    }
    if (archive.find(kSun) != nullptr) {
        (void)Model::read(archive.get(kSun));
        (void)TextureAnimation::read(archive.get("vrbox_sun.btk"));
    }
}

bool hidesSky(std::string_view stage) {
    return stage.starts_with("D_MN07") || stage.starts_with("D_MN09") || stage == "F_SP200";
}

unsigned roomWithSky(const Scene& scene) {
    const std::set<unsigned> outdoor = outdoorRooms(scene);
    const auto found = std::ranges::find_if(scene.files(), [&](const LayoutFile& file) {
        return file.room && outdoor.contains(*file.room);
    });
    if (found == scene.files().end()) {
        fail("{} is indoors and has no sky to take", scene.stage());
    }
    return *found->room;
}

}  // namespace

bool hasSky(const Archive& archive) { return archive.find(kDome) != nullptr; }

std::set<unsigned> outdoorRooms(const Scene& scene) {
    std::set<unsigned> out;
    for (const LayoutFile& file : scene.files()) {
        if (file.room || hidesSky(scene.stage())) {
            continue;
        }
        const Layout layout = Layout::read(file.original);
        const auto* table = layout.find("RTBL");
        for (unsigned room = 0; table != nullptr && room < table->count; ++room) {
            const std::size_t entry = Reader(table->data).at<std::uint32_t>(room * 4);
            if ((Reader(file.original).at<std::uint8_t>(entry + 2) & records::kSkyShown) != 0) {
                out.insert(room);
            }
        }
    }
    return out;
}

Archive packSky(const SkyFiles& files) {
    Archive out;
    for (const auto& [folder, members] : files) {
        for (const auto& [name, data] : members) {
            out.add(folder, name, data);
        }
    }
    return out;
}

std::shared_ptr<const SkyFiles> SkyCache::load(const fs::path& project, const std::string& name) {
    const std::scoped_lock lock(mutex_);
    const fs::path folder = name.empty() ? fs::path() : safePath(project / kSkies, name);
    std::shared_ptr<const SkyFiles>& sky = skies_[folder];
    if (sky == nullptr) {
        SkyFiles files = name.empty() ? plainSky() : readFiles(folder);
        checkSky(files);
        sky = std::make_shared<const SkyFiles>(std::move(files));
    }
    return sky;
}

StageLight takeSky(GameData& game, const std::string& stage, const fs::path& project) {
    const unsigned room = roomWithSky(openStage(game.disc(), stage));
    const Environment environment = game.environment(stage, room);
    if (!hasSky(packSky(environment.files))) {
        fail("{} shows no sky to take", stage);
    }
    const fs::path folder = safePath(project / kSkies, stage);
    courage::requireInside(project, folder);
    for (const auto& [group, files] : environment.files) {
        fs::create_directories(safePath(folder, group));
        for (const auto& [name, data] : files) {
            replaceFile(safePath(folder / group, name), data);
        }
    }
    StageLight out;
    out.day = readDaylight(environment);
    out.sky = stage;
    return out;
}

}  // namespace stagekit::level
