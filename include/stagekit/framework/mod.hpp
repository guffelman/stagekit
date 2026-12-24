#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "stagekit/stage/mod.hpp"
#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

struct ScriptPlace {
    std::string script;
    Vec3 position;
    bool operator==(const ScriptPlace&) const = default;
};

struct StageMod {
    std::string stage;
    std::string title;
    bool isNew = false;
    std::map<std::string, Bytes> overrides;
    std::map<std::string, std::string> scripts;
    std::vector<ScriptPlace> placed;
};

struct Mod {
    ModInfo info;
    std::vector<StageMod> stages;
    std::map<std::string, Bytes> overrides;
    std::map<std::string, Bytes> sounds;
    std::map<std::string, std::string> actorScripts;
    std::map<std::string, std::string> shaders;
    std::vector<std::filesystem::path> texturePacks;
};

}  // namespace stagekit
