#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "stagekit/framework/options.hpp"

namespace stagekit {

struct LinkSetup {
    std::map<std::string, std::string> files;
    std::string command;
    std::function<GameOptions(std::string_view menu, std::string_view values)> readOptions;
};

}  // namespace stagekit
