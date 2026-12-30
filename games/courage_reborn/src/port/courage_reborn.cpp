#include "courage/port/courage_reborn.hpp"

#include "port/launcher.hpp"
#include "port/log.hpp"
#include "port/mods.hpp"
#include "port/options.hpp"
#include "port/saves.hpp"
#include "port/scripting.hpp"

namespace stagekit {

const IModBuilder* CourageReborn::mods() const {
    static const courage::Mods kPart;
    return &kPart;
}

const IScripting* CourageReborn::scripting() const {
    static const courage::Scripting kPart;
    return &kPart;
}

const ILauncher* CourageReborn::launcher() const {
    static const courage::Launcher kPart;
    return &kPart;
}

const ISaves* CourageReborn::saves() const {
    static const courage::Saves kPart;
    return &kPart;
}

const IGameOptions* CourageReborn::options() const {
    static const courage::Options kPart;
    return &kPart;
}

const IGameLog* CourageReborn::log() const {
    static const courage::Log kPart;
    return &kPart;
}

}  // namespace stagekit
