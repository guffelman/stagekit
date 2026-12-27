#pragma once

#include "stagekit/plugin/saves.hpp"

namespace stagekit::courage {

class Saves final : public ISaves {
public:
    [[nodiscard]] std::filesystem::path savesFolder(
        const std::filesystem::path& program) const override;
    [[nodiscard]] bool isSave(const std::filesystem::path& file) const override;
    [[nodiscard]] std::vector<SavedGame> savedGames(
        const std::filesystem::path& file) const override;
};

}  // namespace stagekit::courage
