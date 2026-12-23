#include <iostream>

#include "cli/options.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/process.hpp"

namespace {

using stagekit::cli::Command;

std::vector<Command> allCommands() {
    std::vector<Command> out = stagekit::cli::projectCommands();
#ifdef __APPLE__
    const std::vector<Command> game = stagekit::cli::gameCommands();
    out.insert(out.end(), game.begin(), game.end());
#endif
    const std::vector<Command> disc = stagekit::cli::discCommands();
    out.insert(out.end(), disc.begin(), disc.end());
    return out;
}

int usage(const std::vector<Command>& commands) {
    std::cerr << "usage: stagekit COMMAND ...\n";
    for (const Command& command : commands) {
        std::cerr << std::format("  {} {}\n      {}\n", command.name, command.arguments,
                                 command.help);
    }
    return 2;
}

}  // namespace

int main(int argc, char** argv) {
    const std::vector<std::string> arguments(argv + 1, argv + argc);
    const std::vector<Command> commands = allCommands();
    for (const Command& command : commands) {
        if (arguments.size() < 1 + command.minArguments || arguments[0] != command.name) {
            continue;
        }
        try {
            stagekit::stopChildrenOnExit();
            return command.run({arguments.begin() + 1, arguments.end()});
        } catch (const std::exception& error) {
            std::cerr << "error: " << error.what() << '\n';
            return 1;
        }
    }
    return usage(commands);
}
