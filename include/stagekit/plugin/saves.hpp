#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace stagekit {

struct SavedGame {
    unsigned slot = 0;
    std::string player;
    std::string stage;
};

struct SaveChoice {
    std::filesystem::path file;
    unsigned slot = 0;
};

class ISaves {
public:
    virtual ~ISaves() = default;

    [[nodiscard]] virtual std::filesystem::path savesFolder(
        const std::filesystem::path& program) const = 0;
    [[nodiscard]] virtual bool isSave(const std::filesystem::path& file) const = 0;
    [[nodiscard]] virtual std::vector<SavedGame> savedGames(
        const std::filesystem::path& file) const = 0;
};

}  // namespace stagekit
