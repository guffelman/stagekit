#pragma once

#include <optional>
#include <string>
#include <vector>

#include "stagekit/framework/script_info.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

struct PlaceLink {
    std::string name;
    std::string method;
    Vec3 target;
    std::string actor;
    std::optional<unsigned> room;
    bool operator==(const PlaceLink&) const = default;
};

struct ScriptPlace {
    std::string script;
    Vec3 position;
    ScriptValues values;
    std::vector<PlaceLink> links;
    std::string actor;
    std::optional<unsigned> room;
    bool operator==(const ScriptPlace&) const = default;
};

struct ModSystem {
    std::string script;
    ScriptValues values;
    bool operator==(const ModSystem&) const = default;
};

}  // namespace stagekit
