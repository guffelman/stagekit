#pragma once

#include <string>
#include <vector>

namespace stagekit {

inline constexpr float kPlainShare = 0.5F;

struct ScreenLook {
    float glow = 0;
    float contrast = 0;
    float color = kPlainShare;
    float warmth = kPlainShare;
    float edges = 0;
    float grain = 0;
    float corners = 0;
    float haze = 0;
    float focus = 0;
    bool operator==(const ScreenLook&) const = default;
};

struct ScreenPass {
    std::string name;
    std::vector<std::string> inputs;
    std::string format;
    float scale = 1;
    std::string shader;
};

[[nodiscard]] std::string screenShader(const ScreenLook& look);
[[nodiscard]] std::vector<ScreenPass> screenPasses(const ScreenLook& look);

}  // namespace stagekit
