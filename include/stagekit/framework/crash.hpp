#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace stagekit {

struct Crash {
    std::filesystem::path file;
    std::vector<std::string> calls;
};

struct Doing {
    std::string script;
    std::string file;
};

}  // namespace stagekit
