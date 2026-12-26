#pragma once

#include <array>
#include <optional>
#include <span>
#include <string_view>

#include "stagekit/game/game_data.hpp"

namespace stagekit::shapes {

enum class Side { North, East, South, West };
inline constexpr std::array kSides{Side::North, Side::East, Side::South, Side::West};
inline constexpr float kWallDepth = 40;

struct WallFrame {
    Vec3 outward;
    Vec3 right;
    float distance = 0;
    float width = 0;
};

struct Doorway {
    Side side = Side::North;
    float center = 0;
    float floor = 0;
    float width = 0;
    float height = 0;
    bool operator==(const Doorway&) const = default;
};

struct RoomLooks {
    Look floor;
    Look wall;
    Look ceiling;
};

struct DoorSize {
    float width;
    float height;
};

[[nodiscard]] WallFrame wallFrame(Side side, const Vec3& size);
[[nodiscard]] std::optional<DoorSize> doorSize(std::string_view actor);
enum class RoomDetail { Shaded, Plain };

[[nodiscard]] Model room(const RoomLooks& looks, const Vec3& size,
                         std::span<const Doorway> doorways = {},
                         RoomDetail detail = RoomDetail::Shaded);

}  // namespace stagekit::shapes
