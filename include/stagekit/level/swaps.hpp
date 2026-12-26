#pragma once

#include <map>
#include <string>

namespace stagekit::level {

struct GameFile {
    std::string archive;
    std::string file;

    [[nodiscard]] std::string path() const { return archive + "/" + file; }
    [[nodiscard]] bool empty() const { return file.empty(); }
    auto operator<=>(const GameFile&) const = default;
};

struct Swap {
    GameFile model;
    std::string source;
    std::string motion;
    bool operator==(const Swap&) const = default;
};

using Swaps = std::map<GameFile, Swap>;

}  // namespace stagekit::level
