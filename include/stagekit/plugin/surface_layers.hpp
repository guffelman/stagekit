#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "stagekit/utility/math.hpp"

namespace stagekit {

enum class LayerMix : std::uint8_t { Shares, Stacked, Steps };
enum class TintWay : std::uint8_t { Multiply, Brightness };
enum class DirtWay : std::uint8_t { Mix, Overlay };
enum class DirtShare : std::uint8_t { FirstAlpha, SecondGreen };

struct LayerUv {
    std::uint8_t set = 0;
    Vec2 repeat{1, 1};
    Vec2 offset;
    bool operator==(const LayerUv&) const = default;
};

struct PlacedPicture {
    std::size_t picture = 0;
    LayerUv uv;
    bool clamps = false;
    bool operator==(const PlacedPicture&) const = default;
};

struct LayerTint {
    TintWay way = TintWay::Multiply;
    float strength = 1;
    float amount = 0;
    bool operator==(const LayerTint&) const = default;
};

struct LayerHeight {
    float from = 0;
    float scale = 1;
    float softness = 1;
    bool operator==(const LayerHeight&) const = default;
};

struct LayerWeight {
    std::optional<PlacedPicture> picture;
    std::array<float, 4> channels{};
    bool inverts = false;
    float softness = 1;
    float strength = 1;
    float offset = 0;
    bool usesLayerAlpha = false;
    bool usesHeights = false;
    bool operator==(const LayerWeight&) const = default;
};

struct PaletteColumn {
    std::size_t set = 0;
    std::size_t channel = 0;
    std::size_t rowsDown = 0;
    bool operator==(const PaletteColumn&) const = default;
};

struct ThroughAmount {
    float amount = 0;
    std::optional<float> cut;
    bool operator==(const ThroughAmount&) const = default;
};

struct LayerFade {
    float steepness = 1;
    float from = 0;
    float to = 1;
    bool usesColorAlpha = true;
    bool operator==(const LayerFade&) const = default;
};

struct SurfaceLayer {
    LayerUv uv;
    std::optional<std::size_t> color;
    std::optional<std::size_t> normal;
    std::optional<std::size_t> detail;
    bool invertsMask = false;
    bool tintFollowsMask = false;
    LayerTint vertexTint;
    LayerTint pictureTint;
    float paletteAmount = 0;
    float paletteMasked = 1;
    std::optional<PaletteColumn> paletteColumn;
    std::optional<LayerHeight> height;
    std::optional<LayerWeight> weight;
    std::optional<LayerFade> fade;
    ThroughAmount through;
    bool operator==(const SurfaceLayer&) const = default;
};

struct SurfaceLayers {
    LayerMix mix = LayerMix::Shares;
    std::vector<SurfaceLayer> layers;
    LayerWeight weight;
    float fadeBend = 0;
    std::optional<PlacedPicture> tint;
    bool vertexTintFirst = true;
    bool vertexTintReturns = true;
    bool operator==(const SurfaceLayers&) const = default;
};

struct SurfaceDirt {
    PlacedPicture picture;
    DirtWay way = DirtWay::Mix;
    DirtShare share = DirtShare::FirstAlpha;
    float level = 1;
    float strength = 1;
    std::optional<float> contrast;
    bool operator==(const SurfaceDirt&) const = default;
};

struct FadePart {
    float strength = 1;
    float power = 1;
    bool operator==(const FadePart&) const = default;
};

struct FadeHeight {
    PlacedPicture picture;
    std::size_t channel = 0;
    bool usesColorAlpha = false;
    bool operator==(const FadeHeight&) const = default;
};

struct SurfaceFade {
    float strength = 1;
    float power = 1;
    float steepness = 0;
    std::optional<FadeHeight> height;
    std::optional<FadePart> finish;
    std::optional<FadePart> normal;
    bool operator==(const SurfaceFade&) const = default;
};

struct SurfaceThrough {
    float strength = 0;
    float gain = 1;
    bool followsMask = false;
    ThroughAmount whole;
    bool operator==(const SurfaceThrough&) const = default;
};

struct SurfaceRecolor {
    float amount = 0;
    float scale = 1;
    float masked = 0;
    std::optional<float> brightest;
    bool operator==(const SurfaceRecolor&) const = default;
};

}  // namespace stagekit
