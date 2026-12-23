#include "stagekit/game/settings.hpp"

#include <sstream>

#include "stagekit/utility/files.hpp"

namespace stagekit {

GameSettings readGameSettings(const std::filesystem::path& file) {
    GameSettings out;
    if (!std::filesystem::is_regular_file(file)) {
        return out;
    }
    std::istringstream lines(readText(file));
    std::string section;
    for (std::string line; std::getline(lines, line);) {
        if (line.ends_with('\r')) {
            line.pop_back();
        }
        const std::size_t split = line.find('=');
        if (line.starts_with('[') && line.ends_with(']')) {
            section = line.substr(1, line.size() - 2);
        } else if (split != std::string::npos) {
            out[section][line.substr(0, split)] = line.substr(split + 1);
        }
    }
    return out;
}

void writeGameSettings(const std::filesystem::path& file, const GameSettings& settings) {
    std::string text;
    for (const auto& [section, values] : settings) {
        text += "[" + section + "]\n";
        for (const auto& [key, value] : values) {
            text += key + "=" + value + "\n";
        }
    }
    writeText(file, text);
}

}  // namespace stagekit
