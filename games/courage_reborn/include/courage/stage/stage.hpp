#pragma once

#include <array>
#include <deque>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "courage/game/game_data.hpp"
#include "courage/stage/room.hpp"
#include "courage/stage/stage_camera.hpp"

namespace stagekit {

enum class StageKind : std::uint32_t { Field, Dungeon, Room, BossRoom, CastleTown, CloudSea };

inline constexpr unsigned kMaxSpawn = 0xFE;
inline constexpr std::size_t kMaxNameLength = 7;
inline constexpr std::array<unsigned, 8> kFreeSaveSlots{5, 12, 13, 14, 15, 28, 29, 30};

struct StageSettings {
    StageKind kind = StageKind::Room;
    unsigned saveSlot = 28;
    float nearPlane = 1;
    float farPlane = 160000;
    std::string camera{kUsualCamera};
};

struct Exit {
    std::string stage;
    unsigned room = 0;
    unsigned spawn = 0;
    unsigned layer = 0xF;
};

void checkStageName(std::string_view name);
void checkSettings(const StageSettings& settings);
void checkExit(const Exit& exit, std::size_t before);

class Stage {
public:
    Stage(std::string name, std::string title);

    Room& room(unsigned id);
    unsigned addExit(const Exit& exit);
    void setEnvironment(Environment environment) { environment_ = std::move(environment); }
    void setKind(StageKind kind) { settings_.kind = kind; }
    void setSettings(const StageSettings& settings);
    void setFootstep(unsigned material, unsigned variant, unsigned sound);

    [[nodiscard]] const std::string& name() const { return name_; }
    [[nodiscard]] const std::string& title() const { return title_; }
    [[nodiscard]] const std::deque<Room>& rooms() const { return rooms_; }
    [[nodiscard]] const std::vector<Exit>& exits() const { return exits_; }

    [[nodiscard]] std::vector<std::string> problems(const GameData* game = nullptr) const;
    [[nodiscard]] Bytes stageLayout() const;
    [[nodiscard]] Bytes roomLayout(const Room& room) const;
    [[nodiscard]] Bytes roomArchive(const Room& room) const;
    [[nodiscard]] std::map<std::string, Bytes> build() const;

private:
    [[nodiscard]] RoomEntry roomEntry(unsigned id) const;

    std::string name_;
    std::string title_;
    StageSettings settings_;
    Bytes footsteps_ = defaultFootsteps();
    std::deque<Room> rooms_;
    std::vector<Exit> exits_;
    Environment environment_;
};

}  // namespace stagekit
