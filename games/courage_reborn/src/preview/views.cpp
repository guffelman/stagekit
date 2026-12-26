#include "courage/preview/views.hpp"

#include <algorithm>
#include <set>
#include <string_view>

#include "courage/preview/room_view.hpp"
#include "stagekit/utility/parallel.hpp"

namespace stagekit::preview {
namespace {

constexpr int kWidth = 1280;
constexpr int kHeight = 720;

Bounds collisionBounds(const Room& room) {
    Bounds bounds;
    for (const Triangle& triangle : room.collision().triangles) {
        for (const Vec3& corner : triangle.corners) {
            bounds.add(corner);
        }
    }
    return bounds;
}

struct Picture {
    std::string name;
    const Room* room;
    Camera camera;
};

std::vector<Picture> roomPictures(const Stage& stage) {
    std::vector<Picture> out;
    for (const Room& room : stage.rooms()) {
        const Bounds bounds = collisionBounds(room);
        if (bounds.empty()) {
            continue;
        }
        const std::string prefix = std::format("room{}", room.id());
        out.push_back({prefix + "_above", &room, Camera::above(bounds)});
        out.push_back({prefix + "_corner", &room, Camera::framing(bounds)});
        for (const Spawn& spawn : room.spawns()) {
            out.push_back(
                {std::format("{}_spawn{}", prefix, spawn.id), &room, cameraBehind(spawn)});
        }
    }
    return out;
}

}  // namespace

void writePreviews(const Stage& stage, const std::filesystem::path& folder,
                   const std::vector<View>& views) {
    std::vector<Picture> pictures = roomPictures(stage);
    for (const View& view : views) {
        const auto room = std::ranges::find(stage.rooms(), view.room, &Room::id);
        if (room == stage.rooms().end()) {
            fail("view {} is in room {}, which does not exist", view.name, view.room);
        }
        pictures.push_back({view.name, &*room, view.camera});
    }
    std::set<std::string_view> names;
    for (const Picture& picture : pictures) {
        if (!names.insert(picture.name).second) {
            fail("two pictures of {} are called {}", stage.name(), picture.name);
        }
    }
    forEachInParallel(pictures.size(), [&](std::size_t index) {
        const auto& [name, room, camera] = pictures[index];
        render(*room, kWidth, kHeight, camera)
            .savePng(folder / std::format("{}_{}.png", stage.name(), name));
    });
}

}  // namespace stagekit::preview
