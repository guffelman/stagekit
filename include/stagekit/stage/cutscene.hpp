#pragma once

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/stage/stage.hpp"
#include "stagekit/stage/talk.hpp"

namespace stagekit {

inline constexpr unsigned kFirstCutscene = 100;
inline constexpr unsigned kMaxCutscenes = 100;
inline constexpr std::size_t kMaxShots = 32;

struct CameraView {
    Vec3 eye;
    Vec3 target;
    float fov = 50;
};

enum class Move {
    Stand,
    Walk,
    Run,
    Place,
    Hide,
    Turn,
    Surprise,
    LookAround,
    LookUp,
    Nod,
    Crouch,
    Gape
};

struct Act {
    Move move = Move::Stand;
    Vec3 position;
    float yaw = 0;
};

struct CastClip {
    std::string archive;
    std::string file;
    std::size_t entry = 0;
    bool loops = true;
};

struct CastPart {
    std::string actor;
    Vec3 home;
    Act act;
    std::optional<CastClip> clip;
};

struct Cue {
    std::string name;
    float at = 0;
    std::string values;
};

struct Shot {
    CameraView from;
    std::optional<CameraView> to;
    float seconds = 3;
    std::string text;
    std::uint8_t voice = 0;
    std::uint8_t mood = 0;
    Act link;
    std::vector<CastPart> cast;
    bool fadeIn = false;
    bool fadeOut = false;
    std::optional<int> flag;
    std::optional<int> switchOn;
    std::string signal;
    std::vector<Cue> cues;
};

struct Cutscene {
    std::string name;
    std::string stage;
    unsigned number = kFirstCutscene;
    std::vector<Shot> shots;
    std::optional<Exit> next;
};

[[nodiscard]] std::vector<Cutscene> readCutscenes(std::string_view text);
[[nodiscard]] std::string eventName(const Cutscene& scene);
[[nodiscard]] float paceOf(Move move);
[[nodiscard]] std::set<std::string> cueNames(const std::vector<Cutscene>& scenes);
[[nodiscard]] std::string castFile(const std::vector<Cutscene>& scenes);
[[nodiscard]] std::vector<SpokenLine> spokenLines(const std::vector<Cutscene>& scenes);
[[nodiscard]] Bytes withCutscenes(ByteView stageArchive, const std::vector<Cutscene>& scenes);

}  // namespace stagekit
