#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/framework/mod_info.hpp"
#include "stagekit/framework/screen_look.hpp"
#include "stagekit/framework/script_info.hpp"
#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

inline constexpr std::string_view kModOverrides = "assets/overrides";

struct PlaceLink {
    std::string name;
    std::string method;
    Vec3 target;
    bool operator==(const PlaceLink&) const = default;
};

struct ScriptPlace {
    std::string script;
    Vec3 position;
    ScriptValues values;
    std::vector<PlaceLink> links;
    bool operator==(const ScriptPlace&) const = default;
};

struct PlacedCreature {
    std::string name;
    std::string archive;
    Vec3 position;
    std::int16_t angle = 0;
    float scale = 1;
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

struct ModSystem {
    std::string script;
    ScriptValues values;
    bool operator==(const ModSystem&) const = default;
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

}  // namespace stagekit
