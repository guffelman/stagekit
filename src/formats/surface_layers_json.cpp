#include "formats/surface_layers_json.hpp"

#include <string>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/vertex.hpp"

namespace stagekit {
namespace {

using importer::Json;

constexpr const char* kShares = "shares";
constexpr const char* kStacked = "stacked";
constexpr const char* kSteps = "steps";
constexpr const char* kMultiply = "multiply";
constexpr const char* kBrightness = "brightness";
constexpr const char* kMix = "mix";
constexpr const char* kOverlay = "overlay";
constexpr const char* kFirstAlpha = "firstAlpha";
constexpr const char* kSecondGreen = "secondGreen";

Json pairJson(const Vec2& pair) { return Json::array({pair.u, pair.v}); }

Vec2 pairIn(const Json& entry, const char* name, const Vec2& usual) {
    const auto [u, v] = entry.value(name, std::array<float, 2>{usual.u, usual.v});
    return {u, v};
}

Json pictureJson(std::size_t picture) { return {{"index", picture}}; }

void addPicture(Json& owner, const char* name, std::optional<std::size_t> picture) {
    if (picture) {
        owner[name] = pictureJson(*picture);
    }
}

Json uvJson(const LayerUv& uv) {
    return {{"set", uv.set}, {"repeat", pairJson(uv.repeat)}, {"offset", pairJson(uv.offset)}};
}

LayerUv uvIn(const Json& owner) {
    const Json entry = owner.value("uv", Json::object());
    const auto set = entry.value("set", std::size_t{0});
    if (set >= kUvSets) {
        fail("a material layer uses layout {} of {}", set, kUvSets);
    }
    return {.set = static_cast<std::uint8_t>(set),
            .repeat = pairIn(entry, "repeat", {1, 1}),
            .offset = pairIn(entry, "offset", {})};
}

void addPlaced(Json& owner, const char* name, const std::optional<PlacedPicture>& placed) {
    if (placed) {
        Json out = pictureJson(placed->picture);
        out["uv"] = uvJson(placed->uv);
        out["clamps"] = placed->clamps;
        owner[name] = std::move(out);
    }
}

std::optional<PlacedPicture> placedIn(const Json& owner, const char* name,
                                      const PictureFinder& pictureOf) {
    const auto picture = pictureOf(owner, name);
    if (!picture) {
        return std::nullopt;
    }
    return PlacedPicture{
        .picture = *picture, .uv = uvIn(owner[name]), .clamps = owner[name].value("clamps", false)};
}

Json tintJson(const LayerTint& tint) {
    return {{"way", tint.way == TintWay::Multiply ? kMultiply : kBrightness},
            {"strength", tint.strength},
            {"amount", tint.amount}};
}

LayerTint tintIn(const Json& owner, const char* name) {
    const Json entry = owner.value(name, Json::object());
    const auto way = entry.value("way", std::string(kMultiply));
    if (way != kMultiply && way != kBrightness) {
        fail("a material layer has the unknown tint {}", way);
    }
    return {.way = way == kMultiply ? TintWay::Multiply : TintWay::Brightness,
            .strength = entry.value("strength", 1.0F),
            .amount = entry.value("amount", 0.0F)};
}

void addFadePart(Json& owner, const char* name, const std::optional<FadePart>& part) {
    if (part) {
        owner[name] = {{"strength", part->strength}, {"power", part->power}};
    }
}

std::optional<FadePart> fadePartIn(const Json& owner, const char* name) {
    const auto entry = owner.find(name);
    if (entry == owner.end()) {
        return std::nullopt;
    }
    const FadePart usual;
    return FadePart{.strength = entry->value("strength", usual.strength),
                    .power = entry->value("power", usual.power)};
}

const char* mixName(LayerMix mix) {
    switch (mix) {
        case LayerMix::Shares: return kShares;
        case LayerMix::Stacked: return kStacked;
        case LayerMix::Steps: return kSteps;
    }
    fail("a material mixes its layers in the unknown way {}", static_cast<int>(mix));
}

LayerMix mixNamed(const std::string& name) {
    if (name == kShares) {
        return LayerMix::Shares;
    }
    if (name == kStacked) {
        return LayerMix::Stacked;
    }
    if (name == kSteps) {
        return LayerMix::Steps;
    }
    fail("a material mixes its layers in the unknown way {}", name);
}

Json weightJson(const LayerWeight& weight) {
    Json out{{"channels", weight.channels},      {"inverts", weight.inverts},
             {"softness", weight.softness},      {"strength", weight.strength},
             {"offset", weight.offset},          {"usesLayerAlpha", weight.usesLayerAlpha},
             {"usesHeights", weight.usesHeights}};
    addPlaced(out, "picture", weight.picture);
    return out;
}

LayerWeight weightIn(const Json& entry, const PictureFinder& pictureOf) {
    return {.picture = placedIn(entry, "picture", pictureOf),
            .channels = entry.value("channels", std::array<float, 4>{}),
            .inverts = entry.value("inverts", false),
            .softness = entry.value("softness", 1.0F),
            .strength = entry.value("strength", 1.0F),
            .offset = entry.value("offset", 0.0F),
            .usesLayerAlpha = entry.value("usesLayerAlpha", false),
            .usesHeights = entry.value("usesHeights", false)};
}

FadeHeight fadeHeightIn(const Json& entry, const PictureFinder& pictureOf) {
    const auto picture = placedIn(entry, "picture", pictureOf);
    if (!picture) {
        fail("the height of a material has no picture");
    }
    const FadeHeight out{.picture = *picture,
                         .channel = entry.value("channel", std::size_t{0}),
                         .usesColorAlpha = entry.value("usesColorAlpha", false)};
    if (out.channel >= kColorChannels) {
        fail("the height of a material is in channel {} of {}", out.channel, kColorChannels);
    }
    return out;
}

Json amountJson(const ThroughAmount& through) {
    Json out{{"amount", through.amount}};
    if (through.cut) {
        out["cut"] = *through.cut;
    }
    return out;
}

ThroughAmount amountIn(const Json& entry) {
    ThroughAmount out{.amount = entry.value("amount", 0.0F)};
    if (const auto cut = entry.find("cut"); cut != entry.end()) {
        out.cut = cut->get<float>();
    }
    return out;
}

LayerFade layerFadeIn(const Json& entry) {
    const LayerFade usual;
    const LayerFade out{.steepness = entry.value("steepness", usual.steepness),
                        .from = entry.value("from", usual.from),
                        .to = entry.value("to", usual.to),
                        .usesColorAlpha = entry.value("usesColorAlpha", usual.usesColorAlpha)};
    if (out.from == out.to) {
        fail("a material layer fades from height {} to the same height", out.from);
    }
    return out;
}

Json layerJson(const SurfaceLayer& layer) {
    Json out{{"uv", uvJson(layer.uv)},
             {"invertsMask", layer.invertsMask},
             {"tintFollowsMask", layer.tintFollowsMask},
             {"vertexTint", tintJson(layer.vertexTint)},
             {"pictureTint", tintJson(layer.pictureTint)},
             {"paletteAmount", layer.paletteAmount},
             {"paletteMasked", layer.paletteMasked}};
    addPicture(out, "color", layer.color);
    addPicture(out, "normal", layer.normal);
    addPicture(out, "detail", layer.detail);
    if (layer.height) {
        out["height"] = {{"from", layer.height->from},
                         {"scale", layer.height->scale},
                         {"softness", layer.height->softness}};
    }
    if (layer.paletteColumn) {
        out["paletteColumn"] = {{"set", layer.paletteColumn->set},
                                {"channel", layer.paletteColumn->channel},
                                {"rowsDown", layer.paletteColumn->rowsDown}};
    }
    if (layer.weight) {
        out["weight"] = weightJson(*layer.weight);
    }
    if (layer.fade) {
        out["fade"] = {{"steepness", layer.fade->steepness},
                       {"from", layer.fade->from},
                       {"to", layer.fade->to},
                       {"usesColorAlpha", layer.fade->usesColorAlpha}};
    }
    if (layer.through != ThroughAmount{}) {
        out["through"] = amountJson(layer.through);
    }
    return out;
}

PaletteColumn paletteColumnIn(const Json& entry) {
    const PaletteColumn out{.set = entry.at("set").get<std::size_t>(),
                            .channel = entry.at("channel").get<std::size_t>(),
                            .rowsDown = entry.value("rowsDown", std::size_t{0})};
    if (out.set >= kColorSets || out.channel >= kColorChannels) {
        fail("a material layer reads its palette from channel {} of color {}", out.channel,
             out.set);
    }
    return out;
}

SurfaceLayer layerIn(const Json& entry, const PictureFinder& pictureOf) {
    SurfaceLayer out{.uv = uvIn(entry),
                     .color = pictureOf(entry, "color"),
                     .normal = pictureOf(entry, "normal"),
                     .detail = pictureOf(entry, "detail"),
                     .invertsMask = entry.value("invertsMask", false),
                     .tintFollowsMask = entry.value("tintFollowsMask", false),
                     .vertexTint = tintIn(entry, "vertexTint"),
                     .pictureTint = tintIn(entry, "pictureTint"),
                     .paletteAmount = entry.value("paletteAmount", 0.0F),
                     .paletteMasked = entry.value("paletteMasked", 1.0F)};
    if (const auto height = entry.find("height"); height != entry.end()) {
        out.height = {.from = height->value("from", 0.0F),
                      .scale = height->value("scale", 1.0F),
                      .softness = height->value("softness", 1.0F)};
    }
    if (const auto column = entry.find("paletteColumn"); column != entry.end()) {
        out.paletteColumn = paletteColumnIn(*column);
    }
    if (const auto weight = entry.find("weight"); weight != entry.end()) {
        out.weight = weightIn(*weight, pictureOf);
    }
    if (const auto fade = entry.find("fade"); fade != entry.end()) {
        out.fade = layerFadeIn(*fade);
    }
    out.through = amountIn(entry.value("through", Json::object()));
    return out;
}

}  // namespace

Json layersJson(const SurfaceLayers& layers) {
    Json out{{"mix", mixName(layers.mix)},
             {"layers", Json::array()},
             {"weight", weightJson(layers.weight)},
             {"fadeBend", layers.fadeBend},
             {"vertexTintFirst", layers.vertexTintFirst},
             {"vertexTintReturns", layers.vertexTintReturns}};
    for (const SurfaceLayer& layer : layers.layers) {
        out["layers"].push_back(layerJson(layer));
    }
    addPlaced(out, "tint", layers.tint);
    return out;
}

SurfaceLayers layersIn(const Json& entry, const PictureFinder& pictureOf) {
    SurfaceLayers out{.mix = mixNamed(entry.at("mix").get<std::string>()),
                      .weight = weightIn(entry.value("weight", Json::object()), pictureOf),
                      .fadeBend = entry.value("fadeBend", 0.0F),
                      .tint = placedIn(entry, "tint", pictureOf),
                      .vertexTintFirst = entry.value("vertexTintFirst", true),
                      .vertexTintReturns = entry.value("vertexTintReturns", true)};
    for (const Json& layer : entry.at("layers")) {
        out.layers.push_back(layerIn(layer, pictureOf));
    }
    return out;
}

Json dirtJson(const SurfaceDirt& dirt) {
    Json out{{"way", dirt.way == DirtWay::Mix ? kMix : kOverlay},
             {"share", dirt.share == DirtShare::FirstAlpha ? kFirstAlpha : kSecondGreen},
             {"level", dirt.level},
             {"strength", dirt.strength}};
    addPlaced(out, "picture", dirt.picture);
    if (dirt.contrast) {
        out["contrast"] = *dirt.contrast;
    }
    return out;
}

SurfaceDirt dirtIn(const Json& entry, const PictureFinder& pictureOf) {
    const auto way = entry.value("way", std::string(kMix));
    if (way != kMix && way != kOverlay) {
        fail("dirt goes over a material in the unknown way {}", way);
    }
    const auto share = entry.value("share", std::string(kFirstAlpha));
    if (share != kFirstAlpha && share != kSecondGreen) {
        fail("dirt on a material has the unknown share {}", share);
    }
    const auto picture = placedIn(entry, "picture", pictureOf);
    if (!picture) {
        fail("dirt on a material has no picture");
    }
    const SurfaceDirt usual;
    SurfaceDirt out{.picture = *picture,
                    .way = way == kMix ? DirtWay::Mix : DirtWay::Overlay,
                    .share = share == kFirstAlpha ? DirtShare::FirstAlpha : DirtShare::SecondGreen,
                    .level = entry.value("level", usual.level),
                    .strength = entry.value("strength", usual.strength)};
    if (const auto contrast = entry.find("contrast"); contrast != entry.end()) {
        out.contrast = contrast->get<float>();
    }
    return out;
}

Json fadeJson(const SurfaceFade& fade) {
    Json out{{"strength", fade.strength}, {"power", fade.power}, {"steepness", fade.steepness}};
    if (fade.height) {
        out["height"] = {{"channel", fade.height->channel},
                         {"usesColorAlpha", fade.height->usesColorAlpha}};
        addPlaced(out["height"], "picture", fade.height->picture);
    }
    addFadePart(out, "finish", fade.finish);
    addFadePart(out, "normal", fade.normal);
    return out;
}

SurfaceRecolor recolorIn(const Json& entry) {
    const SurfaceRecolor usual;
    SurfaceRecolor out{.amount = entry.value("amount", usual.amount),
                       .scale = entry.value("scale", usual.scale),
                       .masked = entry.value("masked", usual.masked)};
    if (entry.contains("brightest")) {
        out.brightest = entry["brightest"].get<float>();
    }
    return out;
}

Json recolorJson(const SurfaceRecolor& recolor) {
    Json out{{"amount", recolor.amount}, {"scale", recolor.scale}, {"masked", recolor.masked}};
    if (recolor.brightest) {
        out["brightest"] = *recolor.brightest;
    }
    return out;
}

Json throughJson(const SurfaceThrough& through) {
    return {{"strength", through.strength},
            {"gain", through.gain},
            {"followsMask", through.followsMask},
            {"whole", amountJson(through.whole)}};
}

SurfaceThrough throughIn(const Json& entry) {
    const SurfaceThrough usual;
    return {.strength = entry.value("strength", usual.strength),
            .gain = entry.value("gain", usual.gain),
            .followsMask = entry.value("followsMask", usual.followsMask),
            .whole = amountIn(entry.value("whole", Json::object()))};
}

Json leafCutJson(const LeafCut& cut) {
    return {{"lowest", cut.lowest},
            {"strength", cut.strength},
            {"edge", cut.edge},
            {"edgePower", cut.edgePower},
            {"wholeWhenSmall", cut.wholeWhenSmall}};
}

LeafCut leafCutIn(const Json& entry) {
    const LeafCut usual;
    return {.lowest = entry.value("lowest", usual.lowest),
            .strength = entry.value("strength", usual.strength),
            .edge = entry.value("edge", usual.edge),
            .edgePower = entry.value("edgePower", usual.edgePower),
            .wholeWhenSmall = entry.value("wholeWhenSmall", usual.wholeWhenSmall)};
}

SurfaceFade fadeIn(const Json& entry, const PictureFinder& pictureOf) {
    const SurfaceFade usual;
    SurfaceFade out{.strength = entry.value("strength", usual.strength),
                    .power = entry.value("power", usual.power),
                    .steepness = entry.value("steepness", usual.steepness),
                    .finish = fadePartIn(entry, "finish"),
                    .normal = fadePartIn(entry, "normal")};
    if (const auto height = entry.find("height"); height != entry.end()) {
        out.height = fadeHeightIn(*height, pictureOf);
    }
    return out;
}

}  // namespace stagekit
