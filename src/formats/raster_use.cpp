#include "formats/raster_use.hpp"

#include <algorithm>
#include <array>
#include <optional>

#include "stagekit/formats/material_fields.hpp"
#include "stagekit/formats/tev_stage.hpp"

namespace stagekit::tev {
namespace {

constexpr std::uint8_t kFullColor = 0x0C;
constexpr std::uint8_t kFirstCompare = 8;
constexpr std::uint8_t kFromRaster = 0x0A;
constexpr std::size_t kAlphaPart = 3;
constexpr std::array<std::uint8_t, 3> kFirstChannelNames = {0, 2, kFirstChannel};

constexpr std::uint8_t kHalfColor = 0x0D;
constexpr std::uint8_t kFixedConstants = 8;
constexpr float kMostStored = 4;

struct Arguments {
    std::size_t place;
    std::size_t choices;
    std::uint8_t nothing;
    std::uint8_t constant;
    std::optional<std::uint8_t> everything;
};

constexpr Arguments kColor = {1, field::kTevKColorSel, kNoColor, kConstantColor, kFullColor};
constexpr Arguments kAlpha = {10, field::kTevKAlphaSel, kNoAlpha, kConstantAlpha, std::nullopt};
constexpr std::size_t kOperation = 4;
constexpr std::size_t kBias = 5;
constexpr std::size_t kScale = 6;
constexpr std::size_t kClamp = 7;
constexpr std::size_t kOutput = 8;

class Tracer {
public:
    explicit Tracer(const Material& material) : material_(material) {
        for (std::size_t place = 0; place < colors_.size(); ++place) {
            colors_[place] = alphas_[place] = {{}, kMostStored, static_cast<std::uint8_t>(place)};
        }
    }

    FinalUse run() {
        const std::size_t count =
            std::min<std::size_t>(material_.byte(field::kTevStageNum, 0), field::kMostTevStages);
        FinalUse out{colors_[0], alphas_[0]};
        for (stage_ = 0; stage_ < count; ++stage_) {
            readRaster();
            out = {resultOf(kColor), resultOf(kAlpha)};
            colors_[out.color.place] = out.color;
            alphas_[out.alpha.place] = out.alpha;
        }
        return out;
    }

private:
    void readRaster() {
        rasterColor_ = {{}, 0, 0};
        rasterAlpha_ = {{}, 0, 0};
        const std::uint8_t channel = material_.byte(field::kTevOrder + stage_ * 2, 2);
        if (std::ranges::find(kFirstChannelNames, channel) == kFirstChannelNames.end()) {
            return;
        }
        rasterColor_.most = rasterAlpha_.most = 1;
        const std::uint8_t swap = material_.byte(field::kTevSwap + stage_ * 2, 0);
        const std::size_t table = field::kTevSwapTable + swap % 4 * std::size_t{2};
        const auto part = [&](std::size_t at) {
            const std::size_t from =
                material_.values.contains(table) ? material_.byte(table, at) & kAlphaPart : at;
            return RasterUse{from != kAlphaPart, from == kAlphaPart};
        };
        for (std::size_t at = 0; at < kAlphaPart; ++at) {
            rasterColor_.use |= part(at);
        }
        rasterAlpha_.use = part(kAlphaPart);
    }

    [[nodiscard]] Traced constant(const Arguments& kind) const {
        const std::uint8_t choice = material_.record[kind.choices + stage_];
        const bool isFixed = choice < kFixedConstants;
        return {{}, isFixed ? static_cast<float>(kFixedConstants - choice) / kFixedConstants : 1};
    }

    [[nodiscard]] Traced colorArgument(std::uint8_t argument) const {
        if (argument < kTexelColor) {
            return argument % 2 == 0 ? colors_[argument / 2] : alphas_[argument / 2];
        }
        switch (argument) {
            case kRasterColor: return rasterColor_;
            case kRasterAlphaColor: return rasterAlpha_;
            case kConstantColor: return constant(kColor);
            case kHalfColor: return {{}, 0.5F};
            case kNoColor: return {};
            default: return {{}, 1};
        }
    }

    [[nodiscard]] Traced alphaArgument(std::uint8_t argument) const {
        if (argument < kTexelAlpha) {
            return alphas_[argument];
        }
        switch (argument) {
            case kRasterAlpha: return rasterAlpha_;
            case kConstantAlpha: return constant(kAlpha);
            case kNoAlpha: return {};
            default: return {{}, 1};
        }
    }

    [[nodiscard]] Traced resultOf(const Arguments& kind) const {
        const auto value = [&](std::size_t at) {
            return material_.byte(field::kTevStage + stage_ * 2, kind.place + at);
        };
        const auto argument = [&](std::size_t at) {
            return &kind == &kColor ? colorArgument(value(at)) : alphaArgument(value(at));
        };
        const bool compares = value(kOperation) >= kFirstCompare;
        Traced out = argument(3);
        const Traced mixed = compares ? compared(argument(0), argument(1), argument(2))
                                      : between(argument(0), argument(1), argument(2),
                                                value(0) == value(1), value(2) == kind.everything);
        out.use |= mixed.use;
        out.most += compares || value(kOperation) == 0 ? mixed.most : 0;
        if (!compares) {
            constexpr std::array<float, 4> kBiases = {0, 0.5F, -0.5F, 0};
            constexpr std::array<float, 4> kScales = {1, 2, 4, 0.5F};
            out.most = (out.most + kBiases[value(kBias) % 4]) * kScales[value(kScale) % 4];
        }
        out.most = std::clamp(out.most, 0.0F, value(kClamp) != 0 ? 1 : kMostStored);
        out.place = value(kOutput) % 4;
        return out;
    }

    static Traced compared(const Traced& left, const Traced& right, const Traced& chosen) {
        if (chosen.most == 0) {
            return {};
        }
        Traced out = chosen;
        out.use |= left.use;
        out.use |= right.use;
        return out;
    }

    static Traced between(const Traced& from, const Traced& to, const Traced& amount, bool same,
                          bool whole) {
        if (amount.most == 0) {
            return from;
        }
        if (same || whole) {
            return to;
        }
        if (from.most == 0 && to.most == 0) {
            return {};
        }
        Traced out = amount;
        out.use |= from.use;
        out.use |= to.use;
        out.most = std::max(from.most, to.most);
        return out;
    }

    const Material& material_;
    std::array<Traced, 4> colors_{};
    std::array<Traced, 4> alphas_{};
    Traced rasterColor_;
    Traced rasterAlpha_;
    std::size_t stage_ = 0;
};

}  // namespace

RasterUse& RasterUse::operator|=(const RasterUse& other) {
    color = color || other.color;
    alpha = alpha || other.alpha;
    return *this;
}

FinalUse finalUse(const Material& material) { return Tracer(material).run(); }

bool movesTextures(const Material& material) {
    const std::size_t count =
        std::min<std::size_t>(material.byte(field::kTexGenNum, 0), kTextureSlots);
    for (std::size_t index = 0; index < count; ++index) {
        if (material.byte(field::kTexCoord + index * 2, 0) == kFromRaster) {
            return true;
        }
    }
    return false;
}

}  // namespace stagekit::tev
