#include "stagekit/formats/plain_material.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "stagekit/formats/material_fields.hpp"
#include "stagekit/formats/tev_stage.hpp"
#include "stagekit/utility/numbers.hpp"

namespace stagekit {
namespace {

constexpr std::uint8_t kFirstMatrix = 0x1E;
constexpr std::uint8_t kFirstUvs = 4;
constexpr std::array<std::uint8_t, 4> kFromNormals = {0, 1, 0x3C, 0xFF};

constexpr std::uint8_t kKonstAlpha0 = 0x1C;
constexpr std::uint8_t kGlowConstant = 2;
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

Bytes scrolling(const TextureTransform& start = {}) {
    Writer out;
    out.put<std::uint32_t>(0x0100FFFF);
    out.put(Vec3{0.5F, 0.5F, 0.5F});
    out.put<float>(start.scale.u);
    out.put<float>(start.scale.v);
    out.put<std::int16_t>(static_cast<std::int16_t>(std::lround(start.angle)));
    out.put<std::uint16_t>(0xFFFF);
    out.put<float>(start.offset.u);
    out.put<float>(start.offset.v);
    for (int cell = 0; cell < 16; ++cell) {
        out.put<float>(cell % 5 == 0 ? 1 : 0);
    }
    return out.take();
}

}  // namespace

bool isTranslucent(const Material& material) { return material.record[0] == kTranslucent; }

bool needsOrder(const Material& material) {
    const auto found = material.values.find(field::kTexCoord);
    const bool isStrands =
        found != material.values.end() && std::ranges::equal(found->second, kFromNormals);
    return isTranslucent(material) && !isStrands;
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

Material plainMaterial(std::string name, const MaterialStyle& style) {
    Material out;
    out.name = std::move(name);
    out.record.fill(0xFF);
    std::fill_n(out.record.begin() + field::kTevKColorSel, field::kMostTevStages,
                field::kFirstConstantColor);
    std::fill_n(out.record.begin() + field::kTevKAlphaSel, field::kMostTevStages, kKonstAlpha0);
    out.values[field::kCullMode] = {0, 0, 0,
                                    style.doubleSided ? field::kCullNone : field::kCullBack};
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

void addStrands(Material& material, StrandLayer layer) {
    constexpr std::uint8_t kGreater = 4;
    constexpr std::uint8_t kFaintest = 0x07;
    const std::uint8_t writesDepth = layer == StrandLayer::Core ? 1 : 0;
    const Bytes fromVertex = {0, 1, 0, 2, 1, 0, 0xFF, 0xFF};
    setAlphaMode(material, AlphaMode::Blend);
    material.values[field::kZCompLoc] = {0};
    material.values[field::kZMode] = {1, 3, writesDepth, 0xFF};
    material.values[field::kAlphaComp] = {kGreater, kFaintest, 0, 7, 0, 0xFF, 0xFF, 0xFF};
    material.values[field::kTexCoord] = {kFromNormals.begin(), kFromNormals.end()};
    material.values[field::kColorChanNum] = {2};
    material.values[field::kColorChan + 4] = fromVertex;
    material.values[field::kColorChan + 6] = fromVertex;
}

void addScrolling(Material& material, std::uint8_t slot) {
    const auto matrix = static_cast<std::uint8_t>(kFirstMatrix + slot * 3);
    material.values[field::kTexCoord + slot * 2U] = {1, 4, matrix, 0xFF};
    material.values[field::kTexMtx + slot * 2U] = scrolling();
}

void addMove(Material& material, std::uint8_t slot, std::vector<TextureTransform> frames) {
    material.values[field::kTexCoord + slot * 2U].at(2) =
        static_cast<std::uint8_t>(kFirstMatrix + slot * 3);
    material.values[field::kTexMtx + slot * 2U] = scrolling(frames.front());
    material.moves.push_back({slot, std::move(frames)});
}

std::uint8_t addCoordinate(Material& material, std::uint8_t uvs) {
    const std::uint8_t slot = material.byte(field::kTexGenNum, 0);
    material.values[field::kTexGenNum] = {static_cast<std::uint8_t>(slot + 1)};
    material.values[field::kTexCoord + slot * 2U] = {1, static_cast<std::uint8_t>(kFirstUvs + uvs),
                                                     0x3C, 0xFF};
    return slot;
}

void addGlow(Material& material, const std::array<float, 3>& color,
             std::optional<GlowPicture> picture) {
    const std::uint8_t stage = material.byte(field::kTevStageNum, 0);
    material.values[field::kTevStageNum] = {static_cast<std::uint8_t>(stage + 1)};
    material.record[field::kTevKColorSel + stage] = field::kFirstConstantColor + kGlowConstant;
    material.values[field::kTevKColor + kGlowConstant * 2] = {toSrgb(color[0]), toSrgb(color[1]),
                                                              toSrgb(color[2]), 0xFF};
    tev::Stage glow{
        .color = {tev::kConstantColor, tev::kNoColor, tev::kNoColor, tev::kPreviousColor},
        .alpha = {tev::kNoAlpha, tev::kNoAlpha, tev::kNoAlpha, tev::kPreviousAlpha}};
    if (picture) {
        glow.color = {tev::kNoColor, tev::kConstantColor, tev::kTexelColor, tev::kPreviousColor};
        glow.texture = picture->slot;
        glow.coordinate = picture->coordinate;
    }
    tev::setStage(material, stage, glow);
}

}  // namespace stagekit
