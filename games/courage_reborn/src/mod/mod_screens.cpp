#include "mod/mod_screens.hpp"

#include <array>
#include <format>
#include <nlohmann/json.hpp>
#include <string_view>
#include <utility>

#include "courage/embedded.hpp"
#include "mod/shader_code.hpp"
#include "stagekit/framework/screen_look.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr std::string_view kAcross = "1, 0";
constexpr std::string_view kDown = "0, 1";
constexpr float kMostColor = 2;
constexpr float kMostWarmth = 0.5F;
constexpr float kMostEdges = 0.95F;
constexpr float kMostGrain = 0.16F;
constexpr int kHighestStart = 0xA0;
constexpr int kLowestStart = 0x30;
constexpr int kGlowWidth = 0x58;
constexpr int kStrongestGlow = 0xE0;

json glowOf(float glow) {
    if (glow == 0) {
        return nullptr;
    }
    const int start =
        kHighestStart - static_cast<int>(static_cast<float>(kHighestStart - kLowestStart) * glow);
    return {start, kGlowWidth, static_cast<int>(kStrongestGlow * glow)};
}

std::string filled(std::string_view shader, const ScreenLook& look) {
    const std::array<std::pair<std::string_view, float>, 8> values{{
        {"@color@", look.color * kMostColor},
        {"@warmth@", (look.warmth - kPlainShare) * kMostWarmth},
        {"@contrast@", look.contrast},
        {"@edges@", look.edges * kMostEdges},
        {"@grain@", look.grain * kMostGrain},
        {"@corners@", look.corners},
        {"@haze@", look.haze},
        {"@focus@", look.focus},
    }};
    std::string out(shader);
    replaceAll(out, "@grade@", courage::embedded::kScreenGrade);
    for (const auto& [name, value] : values) {
        replaceAll(out, name, std::format("{:.4f}", value));
    }
    return out;
}

ScreenPass spread(std::string name, std::string from, std::string_view way, float scale) {
    std::string shader(courage::embedded::kScreenSpread);
    replaceAll(shader, "@from@", from);
    replaceAll(shader, "@way@", way);
    return {std::move(name), {std::move(from)}, "rgba16f", scale, std::move(shader)};
}

json toJson(const std::vector<ScreenPass>& passes) {
    json out = json::array();
    for (const ScreenPass& pass : passes) {
        out.push_back({{"name", pass.name},
                       {"inputs", pass.inputs},
                       {"format", pass.format},
                       {"scale", pass.scale},
                       {"shader", pass.shader}});
    }
    return out;
}

}  // namespace

std::string screenShader(const ScreenLook& look) {
    return filled(courage::embedded::kScreenShader, look);
}

std::vector<ScreenPass> screenPasses(const ScreenLook& look) {
    return {
        {"rough", {"depth"}, "r16f", 0.5F, std::string(courage::embedded::kScreenCorners)},
        {"corners",
         {"rough", "depth"},
         "r16f",
         0.5F,
         std::string(courage::embedded::kScreenSoften)},
        {"bright", {"frame"}, "rgba16f", 0.25F, std::string(courage::embedded::kScreenBright)},
        spread("haloAcross", "bright", kAcross, 0.25F),
        spread("halo", "haloAcross", kDown, 0.25F),
        spread("airAcross", "halo", kAcross, 0.125F),
        spread("air", "airAcross", kDown, 0.125F),
        spread("blurredAcross", "frame", kAcross, 0.5F),
        spread("blurred", "blurredAcross", kDown, 0.5F),
        {"finish",
         {"frame", "depth", "corners", "halo", "air", "blurred"},
         "rgba8",
         1,
         filled(courage::embedded::kScreenFinish, look)},
    };
}

std::string screensOf(const Mod& mod) {
    json out;
    for (const StageMod& stage : mod.stages) {
        if (stage.look != ScreenLook{}) {
            out[stage.stage] = {{"shader", courage::onlyWorld(screenShader(stage.look))},
                                {"passes", toJson(screenPasses(stage.look))},
                                {"glow", glowOf(stage.look.glow)}};
        }
    }
    return out.is_null() ? "" : out.dump();
}

}  // namespace stagekit
