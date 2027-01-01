#include "play/photo.hpp"

#include <algorithm>
#include <iostream>
#include <sstream>

#include "courage/embedded.hpp"
#include "play/probe.hpp"
#include "stagekit/framework/start_place.hpp"
#include "stagekit/import/image_file.hpp"
#include "stagekit/play/window.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::play {
namespace {

constexpr int kStartSeconds = 60;
constexpr int kViewSeconds = 5;
constexpr int kPointSeconds = 20;
constexpr float kNoon = 12;
constexpr int kSheetColumns = 2;
constexpr int kSheetWidth = 800;

void saveSheet(const std::vector<std::filesystem::path>& photos,
               const std::filesystem::path& target) {
    std::vector<Image> images;
    int height = 0;
    for (const std::filesystem::path& photo : photos) {
        const Image image = importer::decodeImage(readFile(photo));
        images.push_back(image.scaled(kSheetWidth, image.height * kSheetWidth / image.width));
        height = std::max(height, images.back().height);
    }
    const int count = static_cast<int>(images.size());
    Image sheet(kSheetWidth * std::min(count, kSheetColumns),
                height * ((count + kSheetColumns - 1) / kSheetColumns));
    for (int index = 0; index < count; ++index) {
        sheet.paste(images[static_cast<std::size_t>(index)], index % kSheetColumns * kSheetWidth,
                    index / kSheetColumns * height);
    }
    sheet.savePng(target);
    std::cout << target.string() << std::endl;
}

std::vector<std::filesystem::path> modsOf(const PhotoOptions& options) {
    return options.mod.empty() ? std::vector<std::filesystem::path>{} : std::vector{options.mod};
}

std::string photoScript(const preview::PhotoPlan& plan, const std::vector<Vec3>& route,
                        const std::vector<preview::View>& views) {
    std::string viewList;
    for (const preview::View& view : views) {
        viewList += std::format("{{ clock = {}, degrees = {}, eye = {}, target = {} }}, ",
                                view.hour * kDegreesPerHour, view.camera.fovY,
                                luaPoint(view.camera.eye), luaPoint(view.camera.target));
    }
    std::string pointList;
    for (const Vec3& point : route) {
        pointList += luaPoint(point) + ", ";
    }
    std::string out(courage::embedded::kPhotoScript);
    replaceAll(out, "@stage@", std::format("\"{}\"", plan.stage));
    replaceAll(out, "@room@", std::format("{}", plan.room));
    replaceAll(out, "@spawn@", std::format("{}", plan.spawn));
    replaceAll(out, "@clock@", std::format("{}", kNoon * kDegreesPerHour));
    replaceAll(out, "@route@", "{ " + pointList + "}");
    replaceAll(out, "@views@", "{ " + viewList + "}");
    return out;
}

}  // namespace

void takePhotos(const preview::PhotoPlan& plan, const PhotoOptions& options) {
    const std::filesystem::path path = cacheFolder() / "runs/photo.log";
    const auto game =
        startProbe(modsOf(options), photoScript(plan, {}, plan.views), options.disc, path);
    GameLog log(path, *game, kStartSeconds + kViewSeconds * static_cast<int>(plan.views.size()));
    std::vector<std::filesystem::path> photos;
    for (;;) {
        std::istringstream words(log.nextReport());
        std::string kind;
        std::size_t number = 0;
        words >> kind >> number;
        if (kind == "done") {
            saveSheet(photos, options.shotFolder / (plan.stage + ".png"));
            return;
        }
        const preview::View& view = plan.views.at(number - 1);
        const std::filesystem::path target =
            options.shotFolder / std::format("{}_{}.png", plan.stage, view.name);
        captureWindow(game->id(), target);
        photos.push_back(target);
        std::cout << target.string() << std::endl;
    }
}

void walkRoute(const preview::PhotoPlan& plan, const PhotoOptions& options) {
    if (plan.route.empty()) {
        fail("{} has no route to walk", plan.stage);
    }
    const std::filesystem::path path = cacheFolder() / "runs/walk.log";
    const auto game =
        startProbe(modsOf(options), photoScript(plan, plan.route, {}), options.disc, path);
    GameLog log(path, *game, kStartSeconds + kPointSeconds * static_cast<int>(plan.route.size()));
    for (std::string line = log.nextReport(); line != "done"; line = log.nextReport()) {
        std::cout << line << std::endl;
    }
    std::cout << "Link walked the whole route" << std::endl;
}

}  // namespace stagekit::play
