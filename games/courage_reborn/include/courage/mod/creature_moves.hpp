#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/framework/script_modules.hpp"

namespace stagekit {

struct Swing {
    float from = 0;
    float to = 0;
    bool usesBlade = false;
};

struct CreatureMove {
    std::string name;
    float stands = 0;
    std::map<std::string, float> numbers;
    std::vector<Swing> swings;
};

struct CreatureMoves {
    float reach = 0;
    std::vector<CreatureMove> moves;
};

struct MoveField {
    std::string move;
    std::optional<std::size_t> swing;
    std::string name;
};

[[nodiscard]] CreatureMoves readMoves(const std::string& script, const ReadModule& read);
[[nodiscard]] std::optional<double> moveNumber(std::string_view script, const MoveField& field);
[[nodiscard]] std::string setMoveNumber(std::string_view script, const MoveField& field,
                                        double value);

}  // namespace stagekit
