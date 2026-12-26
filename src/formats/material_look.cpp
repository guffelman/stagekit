#include "stagekit/formats/material_look.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <ranges>
#include <vector>

#include "stagekit/formats/material_fields.hpp"
#include "stagekit/formats/plain_material.hpp"
#include "stagekit/formats/tev_stage.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kColorArguments = 1;
constexpr std::size_t kAlphaArguments = 10;
constexpr std::size_t kArgumentCount = 4;
constexpr std::size_t kColorSlots = 4;
constexpr std::size_t kShadeCount = 3;
constexpr std::uint8_t kFirstConstantAlpha = 0x10;
constexpr std::uint8_t kFromVertices = 1;
constexpr std::size_t kColorSource = 1;

struct ColorPlace {
    std::string name;
    std::size_t field;
};

void addShade(std::vector<bool>& used, std::uint8_t argument, std::uint8_t first, unsigned step) {
    if (argument >= first && argument < first + kShadeCount * step) {
        used[(argument - first) / step] = true;
    }
}

struct UsedColors {
    std::vector<bool> shades = std::vector<bool>(kColorSlots);
    std::vector<bool> constants = std::vector<bool>(kColorSlots);

    explicit UsedColors(const Material& material) {
        const std::size_t count =
            std::min<std::size_t>(material.byte(field::kTevStageNum, 0), field::kMostTevStages);
        for (std::size_t stage = 0; stage < count; ++stage) {
            add(material, stage);
        }
    }

private:
    void add(const Material& material, std::size_t stage) {
        const std::size_t place = field::kTevStage + stage * 2;
        for (std::size_t index = 0; index < kArgumentCount; ++index) {
            const std::uint8_t color = material.byte(place, kColorArguments + index);
            const std::uint8_t alpha = material.byte(place, kAlphaArguments + index);
            addShade(shades, color, tev::kFirstColor, 2);
            addShade(shades, alpha, tev::kFirstAlpha, 1);
            if (color == tev::kConstantColor) {
                addConstant(material.record[field::kTevKColorSel + stage],
                            field::kFirstConstantColor);
            }
            if (alpha == tev::kConstantAlpha) {
                addConstant(material.record[field::kTevKAlphaSel + stage], kFirstConstantAlpha);
            }
        }
    }

    void addConstant(std::uint8_t choice, std::uint8_t first) {
        if (choice >= first && choice != 0xFF) {
            constants[(choice - first) % kColorSlots] = true;
        }
    }
};

std::vector<ColorPlace> colorPlaces(const Material& material) {
    std::vector<ColorPlace> out;
    const auto add = [&](std::string name, std::size_t place) {
        if (material.values.contains(place)) {
            out.push_back({std::move(name), place});
        }
    };
    if (material.byte(field::kColorChan, kColorSource) != kFromVertices) {
        add("Surface", field::kMatColor);
    }
    const UsedColors used(material);
    for (std::size_t slot = 0; slot < kColorSlots; ++slot) {
        if (used.shades[slot]) {
            add(std::format("Shade {}", slot + 1), field::kTevColor + slot * 2);
        }
    }
    for (std::size_t slot = 0; slot < kColorSlots; ++slot) {
        if (used.constants[slot]) {
            add(std::format("Fixed {}", slot + 1), field::kTevKColor + slot * 2);
        }
    }
    return out;
}

Color readColor(const Bytes& value) {
    const Reader in(value);
    Color out{};
    for (std::size_t channel = 0; channel < out.size(); ++channel) {
        out[channel] = value.size() == out.size() ? in.at<std::uint8_t>(channel)
                                                  : static_cast<std::uint8_t>(std::clamp<int>(
                                                        in.at<std::int16_t>(channel * 2), 0, 255));
    }
    return out;
}

Bytes writeColor(const Color& color, bool wide) {
    Writer out;
    for (const std::uint8_t channel : color) {
        if (wide) {
            out.put<std::int16_t>(channel);
        } else {
            out.put<std::uint8_t>(channel);
        }
    }
    return out.take();
}

std::optional<AlphaMode> alphaOf(const Material& material) {
    for (const AlphaMode mode : {AlphaMode::Opaque, AlphaMode::Mask, AlphaMode::Blend}) {
        Material changed = material;
        setAlphaMode(changed, mode);
        const auto same = [&](std::size_t place, std::size_t size) {
            return std::ranges::all_of(std::views::iota(std::size_t{0}, size), [&](auto at) {
                return changed.byte(place, at) == material.byte(place, at);
            });
        };
        if (changed.record[0] == material.record[0] && same(field::kBlend, 1) &&
            same(field::kZMode, 3)) {
            return mode;
        }
    }
    return std::nullopt;
}

}  // namespace

MaterialLook lookOf(const Material& material) {
    MaterialLook out;
    out.alpha = alphaOf(material);
    out.doubleSided = material.byte(field::kCullMode, 3) == field::kCullNone;
    for (const ColorPlace& place : colorPlaces(material)) {
        out.colors[place.name] = readColor(material.values.at(place.field));
    }
    return out;
}

void setLook(Material& material, const MaterialLook& look) {
    const MaterialLook before = lookOf(material);
    if (look.alpha && look.alpha != before.alpha) {
        setAlphaMode(material, *look.alpha);
    }
    if (look.doubleSided != before.doubleSided) {
        material.values[field::kCullMode] = {
            0, 0, 0, look.doubleSided ? field::kCullNone : field::kCullBack};
    }
    for (const ColorPlace& place : colorPlaces(material)) {
        const auto wanted = look.colors.find(place.name);
        if (wanted != look.colors.end() && wanted->second != before.colors.at(place.name)) {
            Bytes& value = material.values.at(place.field);
            value = writeColor(wanted->second, value.size() != wanted->second.size());
        }
    }
}

}  // namespace stagekit
