#include "port/options.hpp"

#include "courage/port/game_options.hpp"
#include "port/home.hpp"
#include "port/mod_options.hpp"
#include "port/settings_place.hpp"

namespace stagekit::courage {

namespace fs = std::filesystem;

GameOptions Options::readOptions(const GamePlace& place) const {
    GameOptions options = knownOptions();
    readConfig(options, settingsOf(place));
    return options;
}

void Options::setOption(const GamePlace& place, const std::string& id,
                        const OptionValue& value) const {
    GameSettings settings = settingsOf(place);
    writeConfig(settings, id, value);
    writeSettings(place.home, settings);
}

GameOptions Options::readModOptions(const fs::path& home, const fs::path& folder) const {
    return courage::readModOptions(dataIn(home), folder);
}

void Options::setModOption(const fs::path& home, const fs::path& folder, const std::string& id,
                           const OptionValue& value) const {
    courage::setModOption(safeData(home), folder, id, value);
}

void Options::resetModOptions(const fs::path& home, const fs::path& folder) const {
    courage::resetModOptions(safeData(home), folder);
}

}  // namespace stagekit::courage
