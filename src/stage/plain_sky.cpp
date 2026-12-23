#include "stagekit/stage/plain_sky.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <span>
#include <utility>

#include "formats/plain_material.hpp"
#include "formats/still_animation.hpp"
#include "formats/tev_stage.hpp"
#include "formats/texture_encoder.hpp"
#include "stagekit/formats/material_fields.hpp"
#include "stagekit/formats/model.hpp"
#include "stagekit/stage/noise.hpp"
#include "utility/numbers.hpp"

namespace stagekit {
namespace {

using nature::smoothstep;

constexpr std::uint8_t kFirstMatrix = 0x1E;

constexpr int kSides = 24;
constexpr int kCloudWidth = 256;
constexpr int kCloudHeight = 64;
constexpr int kSunSize = 64;
constexpr float kCloudRepeats = 3;

Bytes noFog() {
    constexpr std::size_t kColorAt = 20;
    constexpr std::size_t kSize = 44;
    Bytes out(kSize, 0);
    std::fill_n(out.begin() + kColorAt, 4, std::uint8_t{0xFF});
    return out;
}

Material skyMaterial(std::string name, AlphaMode mode, std::span<const tev::Stage> stages) {
    Material out = plainMaterial(std::move(name), {.alphaMode = mode, .doubleSided = true});
    const std::uint8_t writesDepth = mode == AlphaMode::Opaque ? 1 : 0;
    out.values[field::kZMode] = {0, 3, writesDepth, 0xFF};
    out.values[field::kFog] = noFog();
    out.values[field::kColorChan + 2] = {0, 1, 0, 2, 1, 0, 0xFF, 0xFF};
    out.values[field::kTevStageNum] = {static_cast<std::uint8_t>(stages.size())};
    for (std::size_t index = 0; index < stages.size(); ++index) {
        tev::setStage(out, index, stages[index]);
    }
    return out;
}

Bytes scrolling() {
    Writer out;
    out.put<std::uint32_t>(0x0100FFFF);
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

struct Level {
    float height;
    std::uint8_t alpha = 0xFF;
};

struct Band {
    float radius;
    std::vector<Level> levels;
    float repeats = 1;
};

Vertex bandPoint(const Band& band, int side, std::size_t level) {
    const float across = static_cast<float>(side) / kSides;
    const float angle = 2 * std::numbers::pi_v<float> * across;
    const auto& [height, alpha] = band.levels[level];
    const float flat = std::sqrt(std::fmax(band.radius * band.radius - height * height, 0.0F));
    const float down = static_cast<float>(level) / static_cast<float>(band.levels.size() - 1);
    Vertex out;
    out.position = {std::sin(angle) * flat, height, std::cos(angle) * flat};
    out.normal = {0, 1, 0};
    out.colors[0] = {0xFF, 0xFF, 0xFF, alpha};
    out.uvs[0] = {across * band.repeats, down};
    return out;
}

Mesh bandMesh(const Band& band, std::size_t material) {
    Mesh out;
    out.material = material;
    out.hasColors[0] = true;
    out.hasUvs[0] = true;
    for (std::size_t level = 0; level + 1 < band.levels.size(); ++level) {
        for (int side = 0; side < kSides; ++side) {
            const Vertex a = bandPoint(band, side, level);
            const Vertex b = bandPoint(band, side + 1, level);
            const Vertex c = bandPoint(band, side + 1, level + 1);
            const Vertex d = bandPoint(band, side, level + 1);
            out.vertices.insert(out.vertices.end(), {a, b, c, a, c, d});
        }
    }
    return out;
}

Mesh squareMesh(float half, float depth, std::size_t material) {
    const auto corner = [&](float x, float y) {
        Vertex out;
        out.position = {x * half, y * half, depth};
        out.normal = {0, 0, 1};
        out.colors[0] = {0xFF, 0xFF, 0xFF, 0xFF};
        out.uvs[0] = {(x + 1) / 2, (1 - y) / 2};
        return out;
    };
    Mesh out;
    out.material = material;
    out.hasColors[0] = true;
    out.hasUvs[0] = true;
    out.vertices = {corner(-1, -1), corner(1, -1), corner(1, 1),
                    corner(-1, -1), corner(1, 1),  corner(-1, 1)};
    return out;
}

constexpr tev::Stage kHaze{
    .color = {tev::kFirstColor, tev::kNoColor, tev::kNoColor, tev::kNoColor},
    .alpha = {tev::kNoAlpha, tev::kFirstAlpha, tev::kRasterAlpha, tev::kNoAlpha},
    .channel = tev::kFirstChannel};

Model domeModel() {
    constexpr tev::Stage kDome{{tev::kFirstColor, tev::kNoColor, tev::kNoColor, tev::kNoColor},
                               {tev::kFirstAlpha, tev::kNoAlpha, tev::kNoAlpha, tev::kNoAlpha}};
    Band dome{.radius = 15400, .levels = {}};
    for (int step = 0; step <= 12; ++step) {
        const float up = std::numbers::pi_v<float> * (static_cast<float>(step) / 12 - 0.5F);
        dome.levels.push_back({.height = std::sin(up) * dome.radius});
    }
    const Band haze{.radius = 15000,
                    .levels = {{-15000}, {-300}, {900, 0xD0}, {2400, 0x70}, {6300, 0}}};
    Model out;
    out.materials = {skyMaterial("sky", AlphaMode::Opaque, {{kDome}}),
                     skyMaterial("inner_haze", AlphaMode::Blend, {{kHaze}})};
    out.meshes = {bandMesh(dome, 0), bandMesh(haze, 1)};
    return out;
}

Model hazeModel() {
    const Band haze{.radius = 13500, .levels = {{-13500}, {-200}, {600, 0x90}, {2200, 0}}};
    Model out;
    out.materials = {skyMaterial("outer_haze", AlphaMode::Blend, {{kHaze}})};
    out.meshes = {bandMesh(haze, 0)};
    return out;
}

using Paint = std::function<Color(float across, float down)>;

Texture paintTexture(std::string name, int width, int height, const Paint& paint) {
    Image image(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            image.at(x, y) = paint((static_cast<float>(x) + 0.5F) / static_cast<float>(width),
                                   (static_cast<float>(y) + 0.5F) / static_cast<float>(height));
        }
    }
    return encodeTexture(std::move(name), image,
                         {.wrapT = Wrap::Clamp, .format = TextureFormat::IA8});
}

float puffs(float x, float y, std::uint32_t seed) {
    constexpr float kSwirl = 0.4F;
    const float across = nature::fractalNoise(x * 1.3F, y * 1.3F, 3, seed + 101) * kSwirl;
    const float down = nature::fractalNoise(x * 1.3F, y * 1.3F, 3, seed + 211) * kSwirl;
    return nature::fractalNoise(x + across, y + down, 6, seed);
}

float loopedPuffs(float across, float down, std::uint32_t seed) {
    constexpr float kLoop = 8;
    constexpr float kTall = 3;
    constexpr float kJoin = 0.15F;
    const float x = across * kLoop;
    const float y = down * kTall;
    const float join = smoothstep(1 - kJoin, 1, across);
    return join > 0 ? nature::mix(puffs(x, y, seed), puffs(x - kLoop, y, seed), join)
                    : puffs(x, y, seed);
}

Texture cloudTexture(std::string name, std::uint32_t seed) {
    return paintTexture(
        std::move(name), kCloudWidth, kCloudHeight, [&](float across, float down) -> Color {
            const float edges = smoothstep(0, 0.45F, down) * (1 - smoothstep(0.7F, 1, down));
            const float thickness = loopedPuffs(across, down, seed) - 0.5F * (1 - edges);
            const std::uint8_t light = toByte(0.62F + 0.38F * smoothstep(0, 0.4F, thickness));
            const float cover = smoothstep(-0.06F, 0.28F, thickness) * smoothstep(0, 0.2F, edges);
            return {light, light, light, toByte(cover)};
        });
}

Model cloudModel() {
    constexpr std::array<tev::Stage, 3> kStages{{
        {{tev::kTexelColor, tev::kNoColor, tev::kNoColor, tev::kNoColor},
         {tev::kTexelAlpha, tev::kNoAlpha, tev::kNoAlpha, tev::kNoAlpha},
         0,
         0},
        {{tev::kNoColor, tev::kTexelColor, tev::kPreviousColor, tev::kNoColor},
         {tev::kTexelAlpha, tev::kNoAlpha, tev::kNoAlpha, tev::kPreviousAlpha},
         1,
         1},
        {{tev::kFirstColor, tev::kConstantColor, tev::kPreviousColor, tev::kNoColor},
         {tev::kNoAlpha, tev::kFirstAlpha, tev::kPreviousAlpha, tev::kNoAlpha}},
    }};
    const auto material = [&](const char* name) {
        Material out = skyMaterial(name, AlphaMode::Blend, kStages);
        out.values[field::kTexGenNum] = {2};
        for (std::uint8_t slot = 0; slot < 2; ++slot) {
            const auto matrix = static_cast<std::uint8_t>(kFirstMatrix + slot * 3);
            out.values[field::kTexCoord + slot * 2U] = {1, 4, matrix, 0xFF};
            out.values[field::kTexMtx + slot * 2U] = scrolling();
            out.textures[slot] = slot;
        }
        return out;
    };
    const Band far{.radius = 14500, .levels = {{6200}, {3000}, {200}}, .repeats = kCloudRepeats};
    const Band near{
        .radius = 14100, .levels = {{3600}, {1900}, {300}}, .repeats = kCloudRepeats + 1};
    Model out;
    out.textures = {cloudTexture("clouds_a", 11), cloudTexture("clouds_b", 29)};
    out.materials = {material("far_clouds"), material("near_clouds")};
    out.meshes = {bandMesh(far, 0), bandMesh(near, 1)};
    return out;
}

Texture discTexture(std::string name, float solid, float edge) {
    return paintTexture(std::move(name), kSunSize, kSunSize,
                        [&](float across, float down) -> Color {
                            const float away = std::hypot(across - 0.5F, down - 0.5F) * 2;
                            const float light = 1 - smoothstep(solid, edge, away);
                            const std::uint8_t value = toByte(light);
                            return {value, value, value, value};
                        });
}

Model sunModel() {
    constexpr tev::Stage kSun{
        {tev::kConstantColor, tev::kFirstColor, tev::kTexelColor, tev::kNoColor},
        {tev::kNoAlpha, tev::kFirstAlpha, tev::kTexelAlpha, tev::kNoAlpha},
        0,
        0};
    const auto material = [&](const char* name, std::size_t texture) {
        Material out = skyMaterial(name, AlphaMode::Blend, {{kSun}});
        out.textures[0] = texture;
        return out;
    };
    Model out;
    out.textures = {discTexture("glow", 0, 1), discTexture("disc", 0.7F, 0.95F)};
    out.materials = {material("glow", 0), material("low_sun", 1), material("high_sun", 1)};
    out.meshes = {squareMesh(1650, -150, 0), squareMesh(720, -160, 1), squareMesh(560, 0, 2)};
    return out;
}

}  // namespace

Archive::Folders plainSky() {
    return {{"bmdp",
             {{"vrbox_sora.bmd", domeModel().write()},
              {"vrbox_kasumim.bmd", hazeModel().write()},
              {"vrbox_kumo.bmd", cloudModel().write()},
              {"vrbox_sun.bmd", sunModel().write()}}},
            {"btk", {{"vrbox_sun.btk", stillAnimation()}}}};
}

}  // namespace stagekit
