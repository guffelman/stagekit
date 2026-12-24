#pragma once

#include <string>
#include <vector>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

struct SavedGame {
    unsigned slot = 0;
    std::string player;
    std::string stage;
};

class SaveCard {
public:
    [[nodiscard]] static SaveCard read(ByteView file);

    [[nodiscard]] const std::vector<SavedGame>& games() const { return games_; }
    [[nodiscard]] Bytes nativeGame(unsigned slot) const;

private:
    std::vector<SavedGame> games_;
    std::vector<Bytes> slots_;
};

}  // namespace stagekit
