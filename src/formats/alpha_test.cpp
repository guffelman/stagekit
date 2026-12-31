#include "formats/alpha_test.hpp"

#include "stagekit/formats/material_fields.hpp"

namespace stagekit {
namespace {

bool holds(std::uint8_t rule, int value, int limit) {
    switch (rule) {
        case 0: return false;
        case 1: return value < limit;
        case 2: return value == limit;
        case 3: return value <= limit;
        case 4: return value > limit;
        case 5: return value != limit;
        case 6: return value >= limit;
        default: return true;
    }
}

bool passes(const Material& material, int value) {
    const auto setting = [&](std::size_t at) { return material.byte(field::kAlphaComp, at); };
    const bool first = holds(setting(0), value, setting(1));
    const bool second = holds(setting(3), value, setting(4));
    switch (setting(2)) {
        case 0: return first && second;
        case 1: return first || second;
        case 2: return first != second;
        default: return first == second;
    }
}

}  // namespace

AlphaTest AlphaTest::of(const Material& material) {
    if (!material.values.contains(field::kAlphaComp)) {
        return {.shown = AlphaRange{}};
    }
    AlphaTest out;
    bool isOpen = false;
    for (int value = 0; value <= 0xFF; ++value) {
        const auto alpha = static_cast<std::uint8_t>(value);
        if (!passes(material, value)) {
            isOpen = false;
            continue;
        }
        std::optional<AlphaRange>& range = out.alsoShown ? out.alsoShown : out.shown;
        if (isOpen) {
            range->last = alpha;
        } else {
            (out.shown ? out.alsoShown : out.shown) = AlphaRange{alpha, alpha};
        }
        isOpen = true;
    }
    return out;
}

}  // namespace stagekit
