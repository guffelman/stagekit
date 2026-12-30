#include "games/commands.hpp"

#include "cli/commands.hpp"

namespace stagekit::cli {

std::vector<Command> builtInCommands() {
    std::vector<Command> out = projectCommands();
#ifdef __APPLE__
    const std::vector<Command> game = gameCommands();
    out.insert(out.end(), game.begin(), game.end());
#endif
    const std::vector<Command> disc = discCommands();
    out.insert(out.end(), disc.begin(), disc.end());
    return out;
}

}  // namespace stagekit::cli
