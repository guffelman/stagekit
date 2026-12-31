#include "formats/paint_steps.hpp"

#include <algorithm>
#include <string>
#include <string_view>

#include "formats/raster_use.hpp"
#include "stagekit/formats/material_fields.hpp"
#include "stagekit/formats/tev_stage.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

constexpr std::uint8_t kFullColor = 0x0C;
constexpr std::uint8_t kFullConstant = 0;
constexpr std::uint8_t kHalfConstant = 4;
constexpr std::uint8_t kHalf = 0x80;
constexpr std::uint8_t kGreaterEach = 14;
constexpr std::size_t kAlphaOperation = 14;
constexpr std::size_t kStepsAt = 0x78;
constexpr std::size_t kStepSize = 0x0C;
constexpr std::size_t kSwapTables = 4;
constexpr std::uint8_t kSpareColor = 2;
constexpr std::array<std::uint8_t, 2> kSetForGround = {1, 3};
constexpr std::string_view kGroundName = "MA";
constexpr std::uint8_t kFirstPart = 0x10;
constexpr std::uint8_t kParts = 4;

constexpr std::size_t kAlphaClamp = 17;
constexpr std::size_t kAlphaPlace = 18;
constexpr std::uint8_t kMostAlpha = 0xFF;
constexpr std::uint8_t kSpareRegister = 3;

using Inputs = std::array<std::uint8_t, 4>;

Inputs colorInputs(Paint paint, std::uint8_t last) {
    switch (paint) {
        case Paint::Multiplies: return {tev::kNoColor, last, tev::kRasterColor, tev::kNoColor};
        case Paint::Replaces:
            return {tev::kNoColor, tev::kNoColor, tev::kNoColor, tev::kRasterColor};
        default: return {tev::kNoColor, last, kFullColor, tev::kNoColor};
    }
}

Inputs alphaInputs(Paint paint, std::uint8_t last) {
    switch (paint) {
        case Paint::Multiplies: return {tev::kNoAlpha, last, tev::kRasterAlpha, tev::kNoAlpha};
        case Paint::Replaces:
            return {tev::kNoAlpha, tev::kNoAlpha, tev::kNoAlpha, tev::kRasterAlpha};
        case Paint::Cuts: return {last, tev::kNoAlpha, tev::kRasterAlpha, tev::kNoAlpha};
        default: return {tev::kNoAlpha, last, tev::kConstantAlpha, tev::kNoAlpha};
    }
}

}  // namespace

void PaintSteps::keep(const AlphaTest& test, Paint alpha) {
    const std::size_t end = material_.byte(field::kTevStageNum, 0);
    if (end != 0 && material_.byte(field::kTevStage + (end - 1) * 2, kAlphaClamp) == 0) {
        add(tev::kNone, Paint::None, Paint::None);
    }
    const bool isMask = alpha == Paint::Cuts && test.shown->first == 0;
    if (!test.alsoShown) {
        keep(*test.shown, isMask);
        return;
    }
    if (test.shown->first > 1 || test.alsoShown->last != kMostAlpha) {
        fail("{} is cut out in a way that leaves no room for painted alpha", material_.name);
    }
    const tev::FinalUse before = tev::finalUse(material_);
    const std::uint8_t last = before.alpha.place;
    const std::uint8_t spare = last == kSpareRegister ? kSpareRegister - 1 : kSpareRegister;
    addTest({.limit = static_cast<std::uint8_t>(test.shown->last + 1),
             .from = last,
             .passed = isMask ? tev::kConstantAlpha : last,
             .to = spare,
             .added = tev::kNoAlpha});
    addTest({.isAbove = true,
             .limit = static_cast<std::uint8_t>(test.alsoShown->first - 1),
             .from = last,
             .passed = last,
             .added = spare});
}

void PaintSteps::keep(const AlphaRange& range, bool isMask) {
    if (range.last != kMostAlpha) {
        const std::uint8_t last = tev::finalUse(material_).alpha.place;
        addTest({.limit = static_cast<std::uint8_t>(range.last + 1),
                 .from = last,
                 .passed = isMask ? tev::kConstantAlpha : last,
                 .added = tev::kNoAlpha});
    }
    if (range.first > 1) {
        const std::uint8_t last = tev::finalUse(material_).alpha.place;
        addTest({.isAbove = true,
                 .limit = static_cast<std::uint8_t>(range.first - 1),
                 .from = last,
                 .passed = last,
                 .added = tev::kNoAlpha});
    }
}

void PaintSteps::addTest(const Test& test) {
    const std::uint8_t color = tev::finalUse(material_).color.place * 2;
    const std::uint8_t left = test.isAbove ? test.from : tev::kConstantAlpha;
    const std::uint8_t right = test.isAbove ? tev::kConstantAlpha : test.from;
    const std::size_t stage =
        addStage(tev::kNone, colorInputs(Paint::None, color),
                 {left, right, test.passed, test.added}, constant(test.limit));
    compareAlpha(stage);
    material_.values.at(field::kTevStage + stage * 2).at(kAlphaPlace) = test.to;
}

void PaintSteps::add(std::uint8_t channel, Paint color, Paint alpha) {
    const tev::FinalUse before = tev::finalUse(material_);
    const auto lastColor = static_cast<std::uint8_t>(before.color.place * 2);
    const std::size_t stage = addStage(channel, colorInputs(color, lastColor),
                                       alphaInputs(alpha, before.alpha.place), kFullConstant);
    if (alpha == Paint::Cuts) {
        compareAlpha(stage);
    }
}

void PaintSteps::addAbove(std::uint8_t limit, std::uint8_t channel, Paint color) {
    const tev::FinalUse before = tev::finalUse(material_);
    const auto lastColor = static_cast<std::uint8_t>(before.color.place * 2);
    compareAlpha(
        addStage(channel, colorInputs(color, lastColor),
                 {before.alpha.place, tev::kConstantAlpha, tev::kRasterAlpha, tev::kNoAlpha},
                 constant(limit)));
}

void PaintSteps::paintLastAlpha(std::uint8_t channel) {
    constexpr std::size_t kChannel = 2;
    constexpr std::size_t kFirstInput = 10;
    const std::size_t last = material_.byte(field::kTevStageNum, 0) - std::size_t{1};
    const Bytes& stage = material_.values.at(field::kTevStage + last * 2);
    const Inputs inputs{stage.at(kFirstInput), stage.at(kFirstInput + 1), stage.at(kFirstInput + 2),
                        stage.at(kFirstInput + 3)};
    const bool isPlain = std::ranges::count(inputs, tev::kNoAlpha) == 3 &&
                         inputs[2] == tev::kNoAlpha && inputs[1] == tev::kNoAlpha &&
                         inputs[0] != tev::kRasterAlpha && inputs[3] != tev::kRasterAlpha;
    if (!isPlain || material_.byte(field::kTevOrder + last * 2, kChannel) != channel ||
        material_.byte(field::kTevSwap + last * 2, 0) != plainSwap()) {
        fail("{} has no step to spare for painted alpha", material_.name);
    }
    const std::uint8_t alpha = inputs[0] == tev::kNoAlpha ? inputs[3] : inputs[0];
    std::ranges::copy(Inputs{tev::kNoAlpha, alpha, tev::kRasterAlpha, tev::kNoAlpha},
                      material_.values.at(field::kTevStage + last * 2).begin() + kFirstInput);
}

void PaintSteps::compareAlpha(std::size_t stage) {
    material_.values.at(field::kTevStage + stage * 2).at(kAlphaOperation) = kGreaterEach;
}

std::size_t PaintSteps::addStage(std::uint8_t channel, const Inputs& color, const Inputs& alpha,
                                 std::uint8_t alphaConstant) {
    const std::size_t at = material_.byte(field::kTevStageNum, 0);
    if (at >= field::kMostTevStages) {
        fail("{} already uses all {} of its steps, so it cannot be painted", material_.name,
             field::kMostTevStages);
    }
    tev::setStage(material_, at,
                  {.color = color, .alpha = alpha, .channel = channel, .swap = plainSwap()});
    material_.record[field::kTevKColorSel + at] = kFullConstant;
    material_.record[field::kTevKAlphaSel + at] = alphaConstant;
    if (const std::size_t place = kStepsAt + at * kStepSize;
        material_.indirect.size() >= place + kStepSize) {
        std::fill_n(material_.indirect.begin() + static_cast<std::ptrdiff_t>(place), kStepSize,
                    std::uint8_t{0});
    }
    material_.values[field::kTevStageNum] = {static_cast<std::uint8_t>(at + 1)};
    return at;
}

std::uint8_t PaintSteps::constant(std::uint8_t value) {
    if (value == kMostAlpha) {
        return kFullConstant;
    }
    if (value == kHalf - 1) {
        return kHalfConstant;
    }
    if (spareUsed_ == 0) {
        spare_ = spareColor();
    }
    Bytes& spare = material_.values[field::kTevKColor + spare_ * 2];
    spare.resize(kParts);
    spare[spareUsed_] = value;
    return static_cast<std::uint8_t>(kFirstPart + spareUsed_++ * kParts + spare_);
}

std::uint8_t PaintSteps::spareColor() const {
    if (!usesConstant(kSpareColor)) {
        return kSpareColor;
    }
    const bool isSetByGame = material_.name.find(kGroundName) != std::string::npos;
    for (const std::uint8_t color : kSetForGround) {
        if (!isSetByGame && !usesConstant(color)) {
            return color;
        }
    }
    fail("{} already uses all of its fixed colors, so its alpha cannot be painted", material_.name);
}

bool PaintSteps::usesConstant(std::uint8_t color) const {
    const auto isUsed = [&](std::uint8_t choice, std::uint8_t first) {
        return choice >= first && choice != 0xFF && choice % kParts == color;
    };
    for (std::size_t stage = 0; stage < material_.byte(field::kTevStageNum, 0); ++stage) {
        if (isUsed(material_.record[field::kTevKColorSel + stage], field::kFirstConstantColor) ||
            isUsed(material_.record[field::kTevKAlphaSel + stage], kFirstPart)) {
            return true;
        }
    }
    return false;
}

std::uint8_t PaintSteps::plainSwap() {
    const Bytes plain = {0, 1, 2, 3};
    for (std::size_t table = 0; table < kSwapTables; ++table) {
        const auto found = material_.values.find(field::kTevSwapTable + table * 2);
        if (found != material_.values.end() && found->second == plain) {
            return static_cast<std::uint8_t>(table);
        }
    }
    for (std::size_t table = 0; table < kSwapTables; ++table) {
        if (!usesSwap(table)) {
            material_.values[field::kTevSwapTable + table * 2] = plain;
            return static_cast<std::uint8_t>(table);
        }
    }
    fail("{} mixes its color channels in every way it can, so it cannot be painted",
         material_.name);
}

bool PaintSteps::usesSwap(std::size_t table) const {
    for (std::size_t stage = 0; stage < material_.byte(field::kTevStageNum, 0); ++stage) {
        const std::size_t place = field::kTevSwap + stage * 2;
        if (material_.byte(place, 0) == table || material_.byte(place, 1) == table) {
            return true;
        }
    }
    return false;
}

}  // namespace stagekit
