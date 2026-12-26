#pragma once

#include <optional>
#include <vector>

#include "stagekit/level/scene.hpp"
#include "stagekit/stage/room_shape.hpp"

namespace stagekit::level {

inline constexpr Vec3 kPlainRoom{1000, 500, 1000};

[[nodiscard]] Matrix frameOf(const Object& object);
[[nodiscard]] Vec3 roomSize(const Object& room);
[[nodiscard]] std::optional<shapes::DoorSize> doorSize(const Object& object);
[[nodiscard]] std::vector<shapes::Doorway> doorwaysOf(const Object& room, const Scene& scene);

}  // namespace stagekit::level
