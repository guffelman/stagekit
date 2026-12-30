#include <format>
#include <iostream>

#include "cli/tool_commands.hpp"
#include "games/commands.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/process.hpp"

namespace {

using stagekit::cli::Command;

std::vector<Command> allCommands() {
    std::vector<Command> out{
        {"convert", "FILE OUT [--size UNITS] [--pixels N] [--format FORMAT]",
         "turn a model or picture into another kind of file", 2, stagekit::cli::convert},
        {"plugins", "[allow NAME]", "show the installed plugins, or let one run", 0,
         stagekit::cli::plugins}};
    const std::vector<Command> games = stagekit::cli::builtInCommands();
    out.insert(out.end(), games.begin(), games.end());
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
        } catch (...) {
            std::cerr << "error: a plugin or a library failed without giving a reason\n";
            return 1;
        }
    }
    return usage(commands);
}
