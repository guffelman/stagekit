#pragma once

#include <string>

namespace stagekit {

struct LogLine {
    enum class Source { Game, Engine, Mods, Command };
    enum class Level { Debug, Info, Warning, Error };

    Source source = Source::Game;
    Level level = Level::Info;
    std::string time;
    std::string mod;
    std::string text;
};

}  // namespace stagekit
