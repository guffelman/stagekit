#pragma once

#include <string>
#include <vector>

#include "cli/options.hpp"

namespace stagekit::cli {

[[nodiscard]] std::vector<Command> discCommands();
[[nodiscard]] std::vector<Command> projectCommands();
[[nodiscard]] std::vector<Command> gameCommands();

[[nodiscard]] std::string buildProject(const std::string& source, const Options& options);

}  // namespace stagekit::cli
