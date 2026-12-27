#include "port/saves.hpp"

#include "port/home.hpp"
#include "port/settings_place.hpp"
#include "stagekit/formats/save_card.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::courage {

namespace fs = std::filesystem;

fs::path Saves::savesFolder(const fs::path& program) const {
    const GameSettings settings = readGameSettings(userSettings(program));
    const std::string chosen = pathIn(settings, "save_folder");
    return chosenData(settings) / (chosen.empty() ? std::string(kSaves) : chosen);
}

bool Saves::isSave(const fs::path& file) const { return file.extension() == kSaveExtension; }

std::vector<SavedGame> Saves::savedGames(const fs::path& file) const {
    return SaveCard::read(readFile(file)).games();
}

}  // namespace stagekit::courage
