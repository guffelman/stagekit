#pragma once

#include "stagekit/plugin/game.hpp"

namespace stagekit {

class CourageReborn final : public IGame {
public:
    [[nodiscard]] std::string id() const override { return "courage-reborn"; }
    [[nodiscard]] std::string title() const override { return "Courage Rebirthed"; }
    [[nodiscard]] const IModBuilder* mods() const override;
    [[nodiscard]] const IScripting* scripting() const override;
    [[nodiscard]] const ILauncher* launcher() const override;
    [[nodiscard]] const ISaves* saves() const override;
    [[nodiscard]] const IGameOptions* options() const override;
    [[nodiscard]] const IGameLog* log() const override;
};

}  // namespace stagekit
