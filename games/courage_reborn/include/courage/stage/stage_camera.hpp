#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace stagekit {

struct StageCamera {
    std::string_view name;
    std::string_view title;
    std::string_view use;
};

inline constexpr std::array<StageCamera, 10> kStageCameras{{
    {"Room", "Indoors", "Close behind Link, for houses and rooms"},
    {"DungeonS", "Dungeon", "The camera of most dungeons"},
    {"FieldS", "Open land", "Moves far back when Link runs"},
    {"FieldWide", "Open land, far back", "Shows more of the land around Link"},
    {"Wide", "Wide view", "Stretches the view, for big halls"},
    {"Boss02", "Boss fight", "Low and narrow, looks up at a boss"},
    {"LV6BOSS", "Big boss", "Twice as far back, for bosses taller than a house"},
    {"LV7BOSS", "Boss in the sky", "Far back and high above Link"},
    {"LV9PigGanon", "Huge boss", "The farthest back"},
    {"Cave", "Crawlspace", "Right behind Link, for tunnels"},
}};
inline constexpr std::string_view kUsualCamera = kStageCameras.front().name;

[[nodiscard]] std::uint8_t cameraNumber(std::string_view name);

}  // namespace stagekit
