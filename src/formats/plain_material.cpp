#include "formats/plain_material.hpp"

#include <algorithm>

#include "formats/tev_stage.hpp"
#include "stagekit/formats/material_fields.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kStageCount = 16;
constexpr std::uint8_t kKonstColor0 = 0x0C;
constexpr std::uint8_t kKonstAlpha0 = 0x1C;
constexpr std::uint8_t kCullNone = 0;
constexpr std::uint8_t kOpaque = 1;
constexpr std::uint8_t kAlphaTest = 2;
constexpr std::uint8_t kTranslucent = 4;
constexpr float kFogStart = 5000;
constexpr float kFogEnd = 25000;
constexpr float kNear = 1;
constexpr float kFar = 160000;
constexpr std::uint8_t kLinearFog = 2;
constexpr std::uint16_t kScreenCenter = 0x140;
constexpr std::uint32_t kFogColor = 0x606060FF;

Bytes fog() {
    Writer out;
    out.put<std::uint8_t>(kLinearFog);
    out.put<std::uint8_t>(0);
    out.put<std::uint16_t>(kScreenCenter);
    for (const float distance : {kFogStart, kFogEnd, kNear, kFar}) {
        out.put<float>(distance);
    }
    out.put<std::uint32_t>(kFogColor);
    for (int step = 0; step < 10; ++step) {
        out.put<std::uint16_t>(0x100);
    }
    return out.take();
}

Bytes nbtScale() {
    Writer out;
    out.put<std::uint32_t>(0x00FFFFFF);
    out.put(Vec3{1, 1, 1});
    return out.take();
}

void setAlphaMode(Material& out, AlphaMode mode) {
    switch (mode) {
        case AlphaMode::Opaque:
            out.record[0] = kOpaque;
            out.values[field::kZCompLoc] = {1};
            out.values[field::kZMode] = {1, 3, 1, 0xFF};
            out.values[field::kAlphaComp] = {7, 0, 1, 7, 0, 0xFF, 0xFF, 0xFF};
            out.values[field::kBlend] = {0, 1, 0, 3};
            return;
        case AlphaMode::Mask:
            out.record[0] = kAlphaTest;
            out.values[field::kZCompLoc] = {0};
            out.values[field::kZMode] = {1, 3, 1, 0xFF};
            out.values[field::kAlphaComp] = {6, 0x80, 0, 3, 0xFF, 0xFF, 0xFF, 0xFF};
            out.values[field::kBlend] = {0, 1, 0, 3};
            return;
        case AlphaMode::Blend:
            out.record[0] = kTranslucent;
            out.values[field::kZCompLoc] = {1};
            out.values[field::kZMode] = {1, 3, 0, 0xFF};
            out.values[field::kAlphaComp] = {7, 0, 1, 7, 0, 0xFF, 0xFF, 0xFF};
            out.values[field::kBlend] = {1, 4, 5, 3};
            return;
    }
}

void setLighting(Material& out, Lighting lighting) {
    const bool lit = lighting == Lighting::World;
    const std::uint8_t enabled = lit ? 1 : 0;
    const std::uint8_t lights = lit ? 0xFE : 0;
    out.values[field::kColorChan] = {enabled, 1, lights, 2, 1, 0, 0xFF, 0xFF};
    out.values[field::kColorChan + 2] = {0, 1, 0, 2, 1, 0, 0xFF, 0xFF};
    out.values[field::kColorChan + 4] = {0, 0, 0, 2, 1, 0, 0xFF, 0xFF};
    out.values[field::kColorChan + 6] = {0, 0, 0, 2, 1, 0, 0xFF, 0xFF};
    for (std::size_t slot = 0; slot < 4; slot += 2) {
        out.values[field::kMatColor + slot] = {0xFF, 0xFF, 0xFF, 0xFF};
        out.values[field::kAmbColor + slot] = {0x43, 0x43, 0x43, 0};
    }
}

}  // namespace

Material plainMaterial(std::string name, const MaterialStyle& style) {
    Material out;
    out.name = std::move(name);
    out.record.fill(0xFF);
    std::fill_n(out.record.begin() + field::kTevKColorSel, kStageCount, kKonstColor0);
    std::fill_n(out.record.begin() + field::kTevKAlphaSel, kStageCount, kKonstAlpha0);
    out.values[field::kCullMode] = {0, 0, 0, style.doubleSided ? kCullNone : field::kCullBack};
    out.values[field::kColorChanNum] = {1};
    out.values[field::kTexGenNum] = {1};
    out.values[field::kTevStageNum] = {1};
    out.values[field::kDither] = {1};
    out.values[field::kTexCoord] = {1, 4, 0x3C, 0xFF};
    tev::setStage(out, 0,
                  {.color = {tev::kNoColor, tev::kTexelColor, tev::kRasterColor, tev::kNoColor},
                   .alpha = {tev::kNoAlpha, tev::kTexelAlpha, tev::kRasterAlpha, tev::kNoAlpha},
                   .texture = 0,
                   .coordinate = 0,
                   .channel = tev::kFirstChannel,
                   .scale = style.lighting == Lighting::World ? tev::kScale4 : tev::kScale1});
    for (std::size_t slot = 0; slot < 8; slot += 2) {
        out.values[field::kTevKColor + slot] = Bytes(4, 0xFF);
        out.values[field::kTevColor + slot] = Bytes(8, 0);
    }
    out.values[field::kTevSwapTable] = {0, 1, 2, 3};
    out.values[field::kFog] = fog();
    out.values[field::kNbtScale] = nbtScale();
    setAlphaMode(out, style.alphaMode);
    setLighting(out, style.lighting);
    return out;
}

}  // namespace stagekit
