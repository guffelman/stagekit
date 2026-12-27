#pragma once

#include <vector>

#include "cli/options.hpp"

namespace stagekit::cli {

int convert(const std::vector<std::string>& arguments);
int plugins(const std::vector<std::string>& arguments);

}  // namespace stagekit::cli
