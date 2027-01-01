#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "courage/mod/screen_look.hpp"
#include "stagekit/framework/mod_info.hpp"
#include "stagekit/framework/script_modules.hpp"
#include "stagekit/framework/script_place.hpp"
#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

inline constexpr std::string_view kModOverrides = "assets/overrides";

struct PlacedCreature {
    std::string name;
    std::string archive;
    Vec3 position;
    std::int16_t angle = 0;
    float scale = 1;
    std::map<std::string, bool> loops;
    bool operator==(const PlacedCreature&) const = default;
};

struct StageMod {
    std::string stage;
    std::string title;
    bool isNew = false;
    std::map<std::string, Bytes> overrides;
    std::map<std::string, std::string> scripts;
    std::vector<ScriptPlace> placed;
    std::vector<PlacedCreature> creatures;
    ScreenLook look;
    float lampShare = 1;
    std::string music;
};

struct Mod {
    ModInfo info;
    std::vector<StageMod> stages;
    std::map<std::string, Bytes> overrides;
    std::map<std::string, Bytes> sounds;
    std::map<std::uint32_t, Bytes> gameSounds;
    std::map<std::string, Bytes> ownSounds;
    std::map<std::string, std::string> actorScripts;
    std::map<std::string, std::string> modules;
    std::map<std::string, Bytes> libraries;
    std::map<std::string, ModSystem> systems;
    std::map<std::string, std::string> shaders;
    std::string menu;
    std::string items;
    std::string missions;
    std::string effects;
    std::string cast;
    std::set<std::string> cues;
    std::map<std::string, Bytes> itemPictures;
    std::map<std::string, std::string> itemUses;
    std::map<std::string, std::string> rigs;
    std::vector<std::filesystem::path> texturePacks;
};

[[nodiscard]] std::string cueList(const std::set<std::string>& cues);
void addModules(Mod& mod, const ReadModule& read);

}  // namespace stagekit
