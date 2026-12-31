#include "port/settings_place.hpp"

#include "game/links.hpp"
#include "port/home.hpp"

namespace stagekit::courage {

namespace fs = std::filesystem;

std::string pathIn(const GameSettings& settings, const std::string& key) {
    const auto paths = settings.find("paths");
    if (paths == settings.end()) {
        return {};
    }
    const auto found = paths->second.find(key);
    return found != paths->second.end() ? found->second : std::string();
}

fs::path chosenData(const GameSettings& settings) {
    const std::string chosen = pathIn(settings, "data_path");
    return chosen.empty() ? userData() : fs::path(chosen);
}

GameSettings settingsOf(const GamePlace& place) {
    const fs::path file = settingsIn(place.home);
    return readGameSettings(fs::exists(file) ? file : userSettings(place.program));
}

fs::path safeData(const fs::path& home) {
    const fs::path own = fs::absolute(home);
    requireNoLinkTo(own.parent_path().parent_path(), own);
    fs::path out = dataIn(own);
    requireInside(own, out);
    return out;
}

void writeSettings(const fs::path& home, const GameSettings& settings) {
    (void)safeData(home);
    const fs::path file = settingsIn(home);
    fs::create_directories(file.parent_path());
    writeGameSettings(file, settings);
}

}  // namespace stagekit::courage
