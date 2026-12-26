#pragma once

#include <string>
#include <vector>

#include "stagekit/framework/mod.hpp"

namespace stagekit {

struct ScreenPass {
    std::string name;
    std::vector<std::string> inputs;
    std::string format;
    float scale = 1;
    std::string shader;
};

[[nodiscard]] std::string screenShader(const ScreenLook& look);
[[nodiscard]] std::vector<ScreenPass> screenPasses(const ScreenLook& look);
[[nodiscard]] std::string screensOf(const Mod& mod);

}  // namespace stagekit
