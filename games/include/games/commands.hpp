#pragma once

#include <vector>

#include "cli/options.hpp"

namespace stagekit::cli {

[[nodiscard]] std::vector<Command> builtInCommands();

}  // namespace stagekit::cli
