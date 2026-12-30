#pragma once

#include <vector>

#include "stagekit/plugin/saves.hpp"
#include "stagekit/utility/bytes.hpp"

namespace stagekit {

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
