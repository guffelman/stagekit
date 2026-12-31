#include "courage/level/light_json.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <format>
#include <nlohmann/json.hpp>
#include <string_view>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_numbers.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit::level {
namespace {

constexpr float kSmallestFlame = 0.25F;
constexpr float kBiggestFlame = 3;

using nlohmann::json;

struct ColorField {
    const char* name;
    Rgb DayPart::* value;
};
struct ScreenField {
    const char* name;
    float ScreenLook::* value;
};
struct ShareField {
    const char* name;
    std::uint8_t DayPart::* value;
};
struct DistanceField {
    const char* name;
    float DayPart::* value;
};

constexpr std::array<ColorField, 9> kColors{{{"sunlight", &DayPart::sunlight},
                                             {"moonlight", &DayPart::moonlight},
                                             {"shade", &DayPart::shade},
                                             {"actorShade", &DayPart::actorShade},
                                             {"fog", &DayPart::fog},
                                             {"sky", &DayPart::sky},
                                             {"horizon", &DayPart::horizon},
                                             {"clouds", &DayPart::clouds},
                                             {"cloudShade", &DayPart::cloudShade}}};
constexpr std::array<ScreenField, 9> kScreen{{{"glow", &ScreenLook::glow},
                                              {"contrast", &ScreenLook::contrast},
                                              {"color", &ScreenLook::color},
                                              {"warmth", &ScreenLook::warmth},
                                              {"edges", &ScreenLook::edges},
                                              {"grain", &ScreenLook::grain},
                                              {"corners", &ScreenLook::corners},
                                              {"haze", &ScreenLook::haze},
                                              {"focus", &ScreenLook::focus}}};
constexpr std::array<ShareField, 3> kShares{{{"cloudCover", &DayPart::cloudCover},
                                             {"cloudShadow", &DayPart::cloudShadow},
                                             {"groundLight", &DayPart::groundLight}}};
constexpr std::array<DistanceField, 2> kDistances{
    {{"fogStart", &DayPart::fogStart}, {"fogEnd", &DayPart::fogEnd}}};

std::string toText(const Rgb& color) {
    return std::format("#{:02x}{:02x}{:02x}", color[0], color[1], color[2]);
}

Rgb readColor(const std::string& text) {
    std::uint32_t value = 0;
    const char* const end = text.data() + text.size();
    if (text.size() != 7 || text.front() != '#' ||
        std::from_chars(text.data() + 1, end, value, 16).ptr != end) {
        fail("{} is not a color like #8090a0", text);
    }
    return {static_cast<std::uint8_t>(value >> 16U), static_cast<std::uint8_t>(value >> 8U),
            static_cast<std::uint8_t>(value)};
}

json toJson(const DayPart& part) {
    json out;
    for (const auto& [name, value] : kColors) {
        out[name] = toText(part.*value);
    }
    for (const auto& [name, value] : kShares) {
        out[name] = part.*value;
    }
    for (const auto& [name, value] : kDistances) {
        out[name] = part.*value;
    }
    return out;
}

json toJson(const ScreenLook& look) {
    json out;
    for (const auto& [name, value] : kScreen) {
        out[name] = look.*value;
    }
    return out;
}

ScreenLook readScreen(const json& in) {
    ScreenLook out;
    for (const auto& [name, value] : kScreen) {
        if (in.contains(name)) {
            out.*value = std::clamp(checkedNumber<float>(in.at(name)), 0.0F, 1.0F);
        }
    }
    return out;
}

DayPart readPart(const json& in) {
    DayPart out;
    for (const auto& [name, value] : kColors) {
        out.*value = readColor(in.at(name).get<std::string>());
    }
    for (const auto& [name, value] : kShares) {
        out.*value = checkedNumber<std::uint8_t>(in.at(name));
    }
    for (const auto& [name, value] : kDistances) {
        out.*value = checkedNumber<float>(in.at(name));
    }
    return out;
}

}  // namespace

json lightToJson(const StageLight& light) {
    json parts = json::array();
    for (const DayPart& part : light.day.parts) {
        parts.push_back(toJson(part));
    }
    return {{"sky", light.sky},
            {"parts", std::move(parts)},
            {"baked", light.baked},
            {"bakeQuality", light.bakeQuality},
            {"screen", toJson(light.screen)},
            {"music", light.music},
            {"camera", light.camera}};
}

json lampToJson(const LampLook& lamp) {
    return {{"color", toText(lamp.color)}, {"reach", lamp.reach}, {"cone", lamp.cone}};
}

LampLook readLamp(const json& in) {
    return {readColor(in.at("color").get<std::string>()), checkedNumber<float>(in.at("reach")),
            std::clamp(checkedNumber<float>(in.at("cone")), 0.0F, kWidestCone)};
}

json flameToJson(const FlameLook& flame) {
    return {{"size", flame.size}, {"height", flame.height}};
}

FlameLook readFlame(const json& in) {
    const auto read = [&](const char* name) {
        return std::clamp(checkedNumber<float>(in.at(name)), kSmallestFlame, kBiggestFlame);
    };
    return {read("size"), read("height")};
}

StageLight readFirstLight(const std::filesystem::path& file) {
    return readLight(parseJson(readText(file)).at(0));
}

StageLight readLight(const json& in) {
    StageLight out;
    const json& parts = in.at("parts");
    if (parts.size() != out.day.parts.size()) {
        fail("light needs {} times of day, not {}", out.day.parts.size(), parts.size());
    }
    std::ranges::transform(parts, out.day.parts.begin(), readPart);
    out.sky = in.value("sky", "");
    out.baked = in.value("baked", false);
    out.bakeQuality = bakeQuality(in.value("bakeQuality", out.bakeQuality)).name;
    out.music = in.value("music", "");
    out.camera = in.value("camera", out.camera);
    out.screen = readScreen(in.value("screen", json::object()));
    return out;
}

}  // namespace stagekit::level
