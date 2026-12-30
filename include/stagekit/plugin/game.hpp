#pragma once

#include <memory>
#include <string>
#include <vector>

#include "stagekit/plugin/game_log.hpp"
#include "stagekit/plugin/game_options.hpp"
#include "stagekit/plugin/launcher.hpp"
#include "stagekit/plugin/mod_builder.hpp"
#include "stagekit/plugin/running_game.hpp"
#include "stagekit/plugin/saves.hpp"
#include "stagekit/plugin/scripting.hpp"
#include "stagekit/plugin/worlds.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {

struct PlaceWord {
    std::string one = "stage";
    std::string many = "stages";
};

class IGame {
public:
    virtual ~IGame() = default;

    [[nodiscard]] virtual std::string id() const = 0;
    [[nodiscard]] virtual std::string title() const = 0;
    [[nodiscard]] virtual std::string missing() const { return {}; }
    [[nodiscard]] virtual PlaceWord placeWord() const { return {}; }
    [[nodiscard]] virtual const IModBuilder* mods() const { return nullptr; }
    [[nodiscard]] virtual const IScripting* scripting() const { return nullptr; }
    [[nodiscard]] virtual const ILauncher* launcher() const { return nullptr; }
    [[nodiscard]] virtual const ISaves* saves() const { return nullptr; }
    [[nodiscard]] virtual const IGameOptions* options() const { return nullptr; }
    [[nodiscard]] virtual const IGameLog* log() const { return nullptr; }
    [[nodiscard]] virtual const IWorlds* worlds() const { return nullptr; }
    [[nodiscard]] virtual const IRunningGames* running() const { return nullptr; }
};

using Games = std::vector<std::shared_ptr<const IGame>>;

template <typename Part>
[[nodiscard]] const Part& required(const Part* part, const IGame& game) {
    if (part == nullptr) {
        fail("{} cannot do that", game.title());
    }
    return *part;
}

}  // namespace stagekit
