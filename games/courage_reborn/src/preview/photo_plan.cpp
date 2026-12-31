#include "courage/preview/photo_plan.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <nlohmann/json.hpp>

#include "courage/preview/room_view.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit::preview {
namespace {

using Json = nlohmann::json;

Json toJson(const Vec3& point) { return {point.x, point.y, point.z}; }

Vec3 pointOf(const Json& value) {
    const auto values = value.get<std::array<float, 3>>();
    return {values[0], values[1], values[2]};
}

bool isPlainName(const std::string& text) {
    return !text.empty() && std::ranges::all_of(text, [](unsigned char letter) {
        return std::isalnum(letter) != 0 || letter == '_' || letter == '-';
    });
}

}  // namespace

PhotoPlan PhotoPlan::of(const Stage& stage, std::vector<View> views, std::vector<Vec3> route) {
    if (stage.rooms().empty()) {
        fail("stage {} has no rooms", stage.name());
    }
    const Room& room = stage.rooms().front();
    if (views.empty()) {
        for (const Spawn& spawn : room.spawns()) {
            views.push_back({std::format("spawn{}", spawn.id), room.id(), cameraBehind(spawn)});
        }
    }
    return {stage.name(), room.id(), room.spawns().empty() ? 0U : room.spawns().front().id,
            std::move(route), std::move(views)};
}

void PhotoPlan::write(const std::filesystem::path& path) const {
    Json list = Json::array();
    for (const View& view : views) {
        list.push_back({{"name", view.name},
                        {"eye", toJson(view.camera.eye)},
                        {"target", toJson(view.camera.target)},
                        {"degrees", view.camera.fovY},
                        {"hour", view.hour}});
    }
    Json points = Json::array();
    for (const Vec3& point : route) {
        points.push_back(toJson(point));
    }
    const Json root{
        {"stage", stage}, {"room", room}, {"spawn", spawn}, {"route", points}, {"views", list}};
    writeText(path, root.dump(2) + "\n");
}

PhotoPlan PhotoPlan::read(const std::filesystem::path& path) {
    PhotoPlan out;
    try {
        const Json root = parseJson(readText(path));
        out.stage = root.at("stage").get<std::string>();
        out.room = root.value("room", 0U);
        out.spawn = root.value("spawn", 0U);
        for (const Json& point : root.value("route", Json::array())) {
            out.route.push_back(pointOf(point));
        }
        for (const Json& entry : root.at("views")) {
            View view;
            view.name = entry.at("name").get<std::string>();
            view.room = out.room;
            view.camera.eye = pointOf(entry.at("eye"));
            view.camera.target = pointOf(entry.at("target"));
            view.camera.fovY = entry.value("degrees", 50.0F);
            view.hour = entry.value("hour", 12.0F);
            out.views.push_back(view);
        }
    } catch (const Json::exception& error) {
        fail("{} is not a list of views: {}", path.string(), error.what());
    }
    if (out.views.empty() || !isPlainName(out.stage) ||
        !std::ranges::all_of(out.views, isPlainName, &View::name)) {
        fail("{} needs a stage and at least one view, named with plain letters", path.string());
    }
    return out;
}

}  // namespace stagekit::preview
