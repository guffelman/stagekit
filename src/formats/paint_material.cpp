#include "stagekit/formats/paint_material.hpp"

#include <algorithm>
#include <utility>

#include "formats/alpha_test.hpp"
#include "formats/paint_steps.hpp"
#include "formats/raster_use.hpp"
#include "stagekit/formats/material_fields.hpp"
#include "stagekit/formats/plain_material.hpp"
#include "stagekit/formats/tev_stage.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

constexpr std::uint8_t kFromVertices = 1;
constexpr std::size_t kColorSource = 1;
constexpr std::size_t kAmbientSource = 5;
constexpr std::size_t kSecondSet = 4;
constexpr std::size_t kAlphaPart = 3;
constexpr std::uint8_t kFull = 0xFF;
constexpr std::uint8_t kAlways = 7;
constexpr std::uint8_t kGreater = 4;
constexpr std::uint8_t kMostBelowWarpCut = 0x80;
constexpr std::uint8_t kMostStepsBeforeWarp = 3;

struct Part {
    std::size_t first;
    std::size_t count;
    std::size_t channel;
};

constexpr Part kColor = {0, 3, field::kColorChan};
constexpr Part kAlpha = {kAlphaPart, 1, field::kColorChan + 2};

struct Plan {
    std::size_t set = 0;
    Paint step = Paint::None;
    bool isBaked = false;
    bool freesAlpha = false;
    bool isCut = false;
};

bool isBlended(const Material& material) {
    constexpr std::uint8_t kBlends = 1;
    return material.byte(field::kBlend, 0) == kBlends;
}

bool isSolid(const Material& material) { return material.byte(field::kBlend, 0) == 0; }

bool blendsByAlpha(const Material& material) {
    constexpr std::uint8_t kByAlpha = 4;
    constexpr std::uint8_t kByRest = 5;
    const auto byAlpha = [&](std::size_t at) {
        const std::uint8_t factor = material.byte(field::kBlend, at);
        return factor == kByAlpha || factor == kByRest;
    };
    return isBlended(material) && (byAlpha(1) || byAlpha(2));
}

bool canBake(const Material& material, const Part& part, bool surfaceMoves) {
    const bool fromCorners = material.byte(part.channel, kColorSource) == kFromVertices;
    const bool litByCorners = material.byte(part.channel, kAmbientSource) == kFromVertices;
    return fromCorners || (!surfaceMoves && !litByCorners);
}

Material& withWarpCut(Material& material, const PaintWish& wish) {
    if (wish.joinsWarp && wish.alpha) {
        material.values[field::kZCompLoc] = {0};
        material.values[field::kAlphaComp] = {kGreater, kMostBelowWarpCut, 0, 3, 0xFF, 0xFF, 0xFF,
                                              0xFF};
    }
    return material;
}

class PaintTaker {
public:
    PaintTaker(Model& model, std::size_t material, const PaintWish& wish)
        : model_(model),
          index_(material),
          material_(withWarpCut(model.materials.at(material), wish)),
          use_(tev::finalUse(material_)),
          test_(AlphaTest::of(material_)),
          wish_(wish) {}

    PaintSets take() {
        const Plan color = wish_.color ? planColor() : Plan{};
        const Plan alpha = wish_.alpha ? planAlpha() : Plan{};
        const bool turnsSeeThrough =
            wish_.alpha && paintedAlpha(material_) == PaintedAlpha::TurnsSeeThrough;
        if (alpha.freesAlpha) {
            freeAlpha();
        }
        prepare(color, kColor);
        prepare(alpha, kAlpha);
        addSteps(color, alpha);
        if (turnsSeeThrough) {
            setAlphaMode(material_, AlphaMode::Blend);
            material_.values[field::kZMode] = {1, 3, 1, 0xFF};
        }
        if (wish_.joinsWarp) {
            withWarpCut(material_, wish_);
            leaveWarpStep();
        } else if (turnsSeeThrough || alpha.isCut) {
            hideNothing();
        }
        return {color.set, alpha.set};
    }

private:
    [[nodiscard]] Plan planColor() const {
        const bool isDark = use_.color.most == 0;
        const Paint step = isDark ? Paint::Replaces : Paint::Multiplies;
        if (tev::movesTextures(material_)) {
            return {1, step};
        }
        if (use_.color.use.color && !isDark) {
            return canBake(material_, kColor, wish_.surfaceMoves) ? Plan{.isBaked = true}
                                                                  : Plan{1, step};
        }
        return {use_.alpha.use.color ? std::size_t{1} : 0, step};
    }

    [[nodiscard]] Plan planAlpha() const {
        switch (paintedAlpha(material_)) {
            case PaintedAlpha::Unused: fail("painted alpha would not show on {}", material_.name);
            case PaintedAlpha::MixesPictures:
                if (!canBake(material_, kAlpha, wish_.surfaceMoves)) {
                    fail("the alpha of {} moves in the game, so it cannot be painted",
                         material_.name);
                }
                return {.isBaked = true};
            case PaintedAlpha::TurnsSeeThrough:
                return !isNeverShown() && test_.hidesSome() ? planCut(Paint::Cuts)
                                                            : Plan{0, Paint::Replaces};
            case PaintedAlpha::Fades: break;
        }
        if (isNeverShown()) {
            return {.step = Paint::Replaces, .isCut = true};
        }
        if (!test_.showsAll()) {
            return planCut(Paint::Multiplies);
        }
        if (use_.alpha.use.alpha) {
            return canBake(material_, kAlpha, wish_.surfaceMoves) ? Plan{.isBaked = true}
                                                                  : Plan{1, Paint::Multiplies};
        }
        return {0, Paint::Multiplies};
    }

    [[nodiscard]] bool isNeverShown() const {
        const bool showsZero = test_.shown->first == 0;
        return use_.alpha.most == 0 && (isBlended(material_) || !showsZero);
    }

    [[nodiscard]] Plan planCut(Paint step) const {
        if (!use_.alpha.use.alpha) {
            return {.step = step, .isCut = true};
        }
        return canFreeAlpha() ? Plan{.step = step, .freesAlpha = true, .isCut = true}
                              : Plan{.set = 1, .step = step, .isCut = true};
    }

    [[nodiscard]] bool canFreeAlpha() const {
        const bool isLit = material_.byte(kAlpha.channel, 0) != 0;
        if (isLit || wish_.surfaceMoves || !isFull()) {
            return false;
        }
        for (std::size_t stage = 0; stage < material_.byte(field::kTevStageNum, 0); ++stage) {
            if (readsRaster(stage) && (readsConstant(stage) || swapsRaster(stage))) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] bool isFull() const {
        if (material_.byte(kAlpha.channel, kColorSource) != kFromVertices) {
            return surfaceColor()[kAlphaPart] == kFull;
        }
        return std::ranges::all_of(model_.meshes, [&](const Mesh& mesh) {
            return mesh.material != index_ || !mesh.hasColors[0] ||
                   std::ranges::all_of(mesh.vertices, [](const Vertex& vertex) {
                       return vertex.colors[0][kAlphaPart] == kFull;
                   });
        });
    }

    [[nodiscard]] bool hasAlphaInput(std::size_t stage, std::uint8_t input) const {
        constexpr std::size_t kFirstInput = 10;
        for (std::size_t at = 0; at < 4; ++at) {
            if (material_.byte(field::kTevStage + stage * 2, kFirstInput + at) == input) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool readsRaster(std::size_t stage) const {
        return hasAlphaInput(stage, tev::kRasterAlpha);
    }

    [[nodiscard]] bool readsConstant(std::size_t stage) const {
        return hasAlphaInput(stage, tev::kConstantAlpha);
    }

    [[nodiscard]] bool swapsRaster(std::size_t stage) const {
        const std::uint8_t table = material_.byte(field::kTevSwap + stage * 2, 0);
        const auto found = material_.values.find(field::kTevSwapTable + table % 4 * std::size_t{2});
        return found != material_.values.end() && found->second.at(kAlphaPart) != kAlphaPart;
    }

    void freeAlpha() {
        for (std::size_t stage = 0; stage < material_.byte(field::kTevStageNum, 0); ++stage) {
            if (!readsRaster(stage)) {
                continue;
            }
            Bytes& inputs = material_.values.at(field::kTevStage + stage * 2);
            std::replace(inputs.begin() + 10, inputs.begin() + 14, tev::kRasterAlpha,
                         tev::kConstantAlpha);
            material_.record[field::kTevKAlphaSel + stage] = 0;
        }
    }

    void prepare(const Plan& plan, const Part& part) {
        if (plan.isBaked) {
            bake(part);
        } else if (plan.set == 0 && plan.step != Paint::None) {
            clear(0, part, startsAtNothing(plan, part) ? 0 : kFull);
        }
    }

    [[nodiscard]] bool startsAtNothing(const Plan& plan, const Part& part) const {
        return plan.step == Paint::Replaces && (&part == &kColor || isNeverShown());
    }

    void addSteps(const Plan& color, const Plan& alpha) {
        PaintSteps steps(material_);
        if (wish_.joinsWarp && alpha.step == Paint::Cuts) {
            addWarpSteps(steps, color, alpha);
            return;
        }
        if (alpha.isCut && alpha.step != Paint::Replaces) {
            steps.keep(test_, alpha.step);
        }
        const auto on = [](const Plan& plan, std::size_t set) {
            return plan.set == set ? plan.step : Paint::None;
        };
        if (on(color, 0) != Paint::None || on(alpha, 0) != Paint::None) {
            steps.add(tev::kFirstChannel, on(color, 0), on(alpha, 0));
        }
        if (on(color, 1) != Paint::None || on(alpha, 1) != Paint::None) {
            openSecondSet(color);
            steps.add(tev::kSecondChannel, on(color, 1), on(alpha, 1));
        }
    }

    void addWarpSteps(PaintSteps& steps, const Plan& color, const Plan& alpha) {
        if (color.step != Paint::None && color.set != alpha.set) {
            fail("{} has no step to spare for painted alpha", material_.name);
        }
        if (alpha.set == 1) {
            openSecondSet(color);
        }
        const std::uint8_t channel = alpha.set == 0 ? tev::kFirstChannel : tev::kSecondChannel;
        if (material_.byte(field::kTevStageNum, 0) < kMostStepsBeforeWarp) {
            steps.addAbove(kMostBelowWarpCut, channel, color.step);
        } else {
            if (color.step != Paint::None) {
                fail("{} has no step to spare for painted alpha", material_.name);
            }
            steps.paintLastAlpha(channel);
        }
    }

    void leaveWarpStep() const {
        if (material_.byte(field::kTevStageNum, 0) > kMostStepsBeforeWarp) {
            fail("the game adds a step of its own to {}, which leaves no room for paint",
                 material_.name);
        }
    }

    void bake(const Part& part) {
        Bytes& channel = material_.values[part.channel];
        if (channel.empty()) {
            channel = {0, 0, 0, 2, 1, 0, 0xFF, 0xFF};
        }
        const bool fromCorners = channel.at(kColorSource) == kFromVertices;
        fill(0, part, fromCorners ? Bytes(4, kFull) : surfaceColor(), !fromCorners);
        channel[kColorSource] = kFromVertices;
    }

    void clear(std::size_t set, const Part& part, std::uint8_t value) {
        material_.values[part.channel + set * kSecondSet] = {0, kFromVertices, 0,   2, 1,
                                                             0, 0xFF,          0xFF};
        fill(set, part, Bytes(4, value), true);
    }

    void openSecondSet(const Plan& color) {
        if (material_.byte(field::kColorChanNum, 0) > 1) {
            fail("{} already uses both of its colors, so it cannot be painted", material_.name);
        }
        clear(1, kColor, color.step == Paint::Replaces ? 0 : kFull);
        clear(1, kAlpha, kFull);
        material_.values[field::kColorChanNum] = {2};
    }

    void hideNothing() {
        material_.values[field::kZCompLoc] = {0};
        material_.values[field::kAlphaComp] = {kGreater, 0, 0, kAlways, 0, 0xFF, 0xFF, 0xFF};
    }

    [[nodiscard]] Bytes surfaceColor() const {
        const auto found = material_.values.find(field::kMatColor);
        return found == material_.values.end() ? Bytes(4, kFull) : found->second;
    }

    void fill(std::size_t set, const Part& part, const Bytes& color, bool overCorners) {
        for (Mesh& mesh : model_.meshes) {
            if (mesh.material != index_) {
                continue;
            }
            const bool isNew = !std::exchange(mesh.hasColors.at(set), true);
            for (Vertex& vertex : mesh.vertices) {
                Color& corner = vertex.colors[set];
                if (isNew) {
                    corner.fill(kFull);
                }
                if (isNew || overCorners) {
                    std::copy_n(color.begin() + static_cast<std::ptrdiff_t>(part.first), part.count,
                                corner.begin() + static_cast<std::ptrdiff_t>(part.first));
                }
            }
        }
    }

    Model& model_;
    std::size_t index_;
    Material& material_;
    tev::FinalUse use_;
    AlphaTest test_;
    PaintWish wish_;
};

}  // namespace

PaintedAlpha paintedAlpha(const Material& material) {
    if (tev::finalUse(material).color.use.alpha) {
        return PaintedAlpha::MixesPictures;
    }
    if (!AlphaTest::of(material).shown) {
        return PaintedAlpha::Unused;
    }
    if (isSolid(material)) {
        return PaintedAlpha::TurnsSeeThrough;
    }
    return blendsByAlpha(material) ? PaintedAlpha::Fades : PaintedAlpha::Unused;
}

PaintSets takePaint(Model& model, std::size_t material, const PaintWish& wish) {
    return PaintTaker(model, material, wish).take();
}

}  // namespace stagekit
