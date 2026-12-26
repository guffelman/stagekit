#include "formats/reflections.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "stagekit/formats/image.hpp"
#include "stagekit/formats/material_fields.hpp"
#include "stagekit/formats/tev_stage.hpp"
#include "stagekit/formats/texture_encoder.hpp"

namespace stagekit {
namespace {

constexpr int kSize = 64;
constexpr std::uint8_t kFromNormals = 1;
constexpr std::uint8_t kTwoRows = 1;
constexpr std::uint8_t kSecondMatrix = 0x21;
constexpr std::uint8_t kSphereMap = 6;
constexpr std::uint8_t kReflected = 1;

struct Glow {
    Vec2 center;
    Vec2 size;
    std::array<float, 3> color;
};

constexpr std::array<float, 3> kDark{0.05F, 0.055F, 0.07F};
constexpr std::array<Glow, 5> kGlows{{
    {{-0.34F, -0.44F}, {0.2F, 0.13F}, {1.0F, 0.94F, 0.82F}},
    {{-0.25F, -0.3F}, {0.5F, 0.4F}, {0.36F, 0.33F, 0.3F}},
    {{0.72F, 0.05F}, {0.12F, 0.6F}, {0.3F, 0.36F, 0.46F}},
    {{0.05F, 0.72F}, {0.7F, 0.15F}, {0.44F, 0.26F, 0.13F}},
    {{0.3F, -0.08F}, {0.9F, 0.05F}, {0.16F, 0.16F, 0.17F}},
}};

Color seenAt(float x, float y) {
    std::array<float, 3> sum = kDark;
    for (const Glow& glow : kGlows) {
        const float away = std::pow((x - glow.center.u) / glow.size.u, 2.0F) +
                           std::pow((y - glow.center.v) / glow.size.v, 2.0F);
        for (std::size_t channel = 0; channel < sum.size(); ++channel) {
            sum[channel] += glow.color[channel] * std::exp(-away);
        }
    }
    Color out{0, 0, 0, 255};
    std::ranges::transform(sum, out.begin(), [](float value) {
        return static_cast<std::uint8_t>(std::lround(std::min(value, 1.0F) * 255));
    });
    return out;
}

Bytes sphereMatrix() {
    Writer out;
    out.putBytes(std::array<std::uint8_t, 4>{1, kSphereMap, 0xFF, 0xFF});
    out.put(Vec3{0.5F, 0.5F, 0.5F});
    out.put<float>(1);
    out.put<float>(1);
    out.put<std::uint32_t>(0x0000FFFF);
    out.put<float>(0);
    out.put<float>(0);
    for (int cell = 0; cell < 16; ++cell) {
        out.put<float>(cell % 5 == 0 ? 1 : 0);
    }
    return out.take();
}

}  // namespace

Texture surroundings() {
    Image out(kSize, kSize);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const auto across = [](int at) {
                return (static_cast<float>(at) + 0.5F) * 2 / kSize - 1;
            };
            out.at(x, y) = seenAt(across(x), across(y));
        }
    }
    return encodeTexture("surroundings", out, {});
}

void addReflections(Material& material) {
    constexpr std::array kAlpha{tev::kNoAlpha, tev::kNoAlpha, tev::kNoAlpha, tev::kPreviousAlpha};
    material.values[field::kTexGenNum] = {2};
    material.values[field::kTevStageNum] = {4};
    material.values[field::kTexCoord + kReflected * 2U] = {kTwoRows, kFromNormals, kSecondMatrix,
                                                           0xFF};
    material.values[field::kTexMtx + kReflected * 2U] = sphereMatrix();
    tev::setStage(material, 0,
                  {.color = {tev::kNoColor, tev::kNoColor, tev::kNoColor, tev::kTexelColor},
                   .alpha = {tev::kNoAlpha, tev::kNoAlpha, tev::kNoAlpha, tev::kTexelAlpha},
                   .texture = kShineSlot,
                   .coordinate = 0});
    tev::setStage(material, 1,
                  {.color = {tev::kNoColor, tev::kPreviousColor, tev::kTexelColor, tev::kNoColor},
                   .alpha = kAlpha,
                   .texture = kSurroundingsSlot,
                   .coordinate = kReflected});
    tev::setStage(material, 2,
                  {.color = {tev::kTexelColor, tev::kNoColor, tev::kNoColor, tev::kPreviousColor},
                   .alpha = {tev::kNoAlpha, tev::kNoAlpha, tev::kNoAlpha, tev::kTexelAlpha},
                   .texture = 0,
                   .coordinate = 0});
    tev::setStage(material, 3,
                  {.color = {tev::kNoColor, tev::kPreviousColor, tev::kRasterColor, tev::kNoColor},
                   .alpha = {tev::kNoAlpha, tev::kPreviousAlpha, tev::kRasterAlpha, tev::kNoAlpha},
                   .channel = tev::kFirstChannel,
                   .scale = tev::kScale4});
}

}  // namespace stagekit
