#pragma once

#include <string>

namespace stagekit {

struct ModInfo {
    std::string id;
    std::string name;
    std::string description;
    std::string version = "0.1.0";
    std::string author;
    bool operator==(const ModInfo&) const = default;
};

}  // namespace stagekit
