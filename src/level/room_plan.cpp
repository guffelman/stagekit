#include "stagekit/level/room_plan.hpp"

#include <cmath>
#include <filesystem>

#include "stagekit/level/angles.hpp"

namespace stagekit::level {
namespace {

using shapes::DoorSize;
using shapes::Doorway;
using shapes::kSides;
using shapes::kWallDepth;
using shapes::WallFrame;

constexpr std::string_view kDoorwayModel = "doorway";
constexpr DoorSize kDoorwaySize{300, 340};
constexpr float kTouch = 45;
constexpr float kFlat = 5;
constexpr float kParallel = 0.99F;

}  // namespace

Matrix frameOf(const Object& object) {
    Placement place = object.placement();
    place.scale = {1, 1, 1};
    return place.matrix();
}

Vec3 roomSize(const Object& room) {
    return {kPlainRoom.x * room.scale.x, kPlainRoom.y * room.scale.y, kPlainRoom.z * room.scale.z};
}

std::optional<DoorSize> doorSize(const Object& object) {
    if (!object.isModel()) {
        return shapes::doorSize(object.name);
    }
    if (!std::filesystem::path(object.model).stem().string().ends_with(kDoorwayModel)) {
        return std::nullopt;
    }
    return DoorSize{kDoorwaySize.width * object.scale.x, kDoorwaySize.height * object.scale.y};
}

std::vector<Doorway> doorwaysOf(const Object& room, const Scene& scene) {
    const Matrix inside = frameOf(room).inverse();
    const Vec3 size = roomSize(room);
    std::vector<Doorway> out;
    for (const auto& [id, door] : scene.objects()) {
        const auto opening = doorSize(door);
        if (id == room.id || door.file != room.file || !opening) {
            continue;
        }
        const Vec3 at = inside.point(door.position);
        const Vec3 facing = inside.direction(facingOf(door.angle[1]));
        for (const auto side : kSides) {
            const WallFrame wall = shapes::wallFrame(side, size);
            const float depth = dot(at, wall.outward) - wall.distance;
            const float along = dot(at, wall.right);
            if (std::abs(depth - kWallDepth) < kTouch && std::abs(along) < wall.width / 2 &&
                std::abs(dot(facing, wall.outward)) > kParallel && at.y > -kFlat && at.y < size.y) {
                out.push_back(
                    {side, along, at.y < kFlat ? 0 : at.y, opening->width, opening->height});
            }
        }
    }
    return out;
}

}  // namespace stagekit::level
