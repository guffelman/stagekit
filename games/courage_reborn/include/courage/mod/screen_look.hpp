#pragma once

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

}  // namespace stagekit
