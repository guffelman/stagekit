#include "courage/stage/flames.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "courage/embedded.hpp"
#include "stagekit/formats/plain_material.hpp"
#include "stagekit/formats/still_animation.hpp"
#include "stagekit/formats/texture_encoder.hpp"
#include "stagekit/import/image_file.hpp"
#include "stagekit/utility/base64.hpp"

namespace stagekit {
namespace {

const std::string kFire = "fire";
constexpr std::uint16_t kFilmLength = 69;
constexpr std::uint8_t kMarkRed = 253;
constexpr std::uint8_t kMarkGreen = 141;
constexpr std::uint8_t kHaloGreen = 147;
constexpr std::array<std::uint8_t, 2> kLayers{128, 0};
constexpr std::array<Vec2, 6> kCorners{{{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}}};
constexpr unsigned kStarts = 128;
constexpr unsigned kStartStep = 47;
constexpr float kColumns = 10;
constexpr float kRows = 6;
constexpr float kInset = 0.01F;
constexpr float kBase = 0.9F;
constexpr float kTallness = 0.98F;
constexpr float kHeart = 0.35F;

Image filmPicture() { return importer::decodeImage(decodeBase64(courage::embedded::kFire)); }

const Texture& fireFilm() {
    static const Texture film =
        encodeTexture(kFire, filmPicture(), {Wrap::Clamp, Wrap::Clamp, TextureFormat::I8});
    return film;
}

Color fireColor(float brightness, float height) {
    const float heat = std::clamp(
        brightness * brightness * (1.15F - 0.35F * height) - 0.16F * height * height, 0.0F, 1.0F);
    const float shine = heat * (0.5F + 2.4F * heat) + 0.05F;
    const auto channel = [&](float strength) {
        return static_cast<std::uint8_t>(255 * (1 - std::exp(-shine * strength)));
    };
    const float cover = std::clamp((heat - 0.015F) / 0.385F, 0.0F, 1.0F);
    return {channel(9), channel(1.9F), channel(0.34F), static_cast<std::uint8_t>(255 * cover)};
}

Image firstFrame() {
    const Image film = filmPicture();
    Image out(film.width / static_cast<int>(kColumns), film.height / static_cast<int>(kRows));
    for (int y = 0; y < out.height; ++y) {
        const float height = 1 - static_cast<float>(y) / static_cast<float>(out.height);
        for (int x = 0; x < out.width; ++x) {
            out.at(x, y) = fireColor(static_cast<float>(film.at(x, y)[0]) / 255, height);
        }
    }
    return out;
}

Material fireMaterial() {
    Material out = plainMaterial(kFire, {.alphaMode = AlphaMode::Blend, .doubleSided = true});
    out.textures[0] = 0;
    addScrolling(out, 0);
    return out;
}

void addSquare(Mesh& mesh, const Vec3& at, float wide, float tall, float base, const Color& mark) {
    for (const Vec2& corner : kCorners) {
        Vertex vertex;
        vertex.position = at + Vec3{corner.u - 0.5F, (base - corner.v) * tall, 0} * wide;
        vertex.normal = {0, 1, 0};
        vertex.colors[0] = mark;
        vertex.uvs[0] = {std::clamp(corner.u, kInset, 1 - kInset) / kColumns,
                         std::clamp(corner.v, kInset, 1 - kInset) / kRows};
        mesh.vertices.push_back(vertex);
    }
}

}  // namespace

Model flameModel(const std::vector<Lamp>& lamps) {
    Mesh mesh;
    mesh.hasNormals = true;
    mesh.hasColors[0] = true;
    mesh.hasUvs[0] = true;
    unsigned start = 0;
    for (const Lamp& lamp : lamps) {
        const auto size = static_cast<std::uint8_t>(std::min(lamp.flame * kFlameSteps, 255.0F));
        if (size == 0) {
            continue;
        }
        const float wide = static_cast<float>(size) * kFlameUnit;
        start = (start + kStartStep) % kStarts;
        const float tall = kTallness * lamp.flameHeight;
        addSquare(mesh, lamp.position + Vec3{0, wide * tall * kHeart, 0}, wide * kFlameHalo, 1,
                  0.5F, {kMarkRed, kHaloGreen, size, static_cast<std::uint8_t>(start)});
        for (const std::uint8_t layer : kLayers) {
            addSquare(mesh, lamp.position, wide, tall, kBase,
                      {kMarkRed, kMarkGreen, size, static_cast<std::uint8_t>(layer + start)});
        }
    }
    if (mesh.vertices.empty()) {
        return {};
    }
    Model out;
    out.textures = {fireFilm()};
    out.materials = {fireMaterial()};
    out.meshes = {std::move(mesh)};
    return out;
}

Model stillFlame() {
    Model out = flameModel({{.flame = 1}});
    out.textures = {
        encodeTexture(kFire, firstFrame(), {Wrap::Clamp, Wrap::Clamp, TextureFormat::RGB5A3})};
    std::vector<Vertex>& vertices = out.meshes.front().vertices;
    vertices.erase(vertices.begin(), vertices.begin() + kCorners.size());
    vertices.resize(kCorners.size());
    for (Vertex& vertex : vertices) {
        vertex.colors[0] = {0xFF, 0xFF, 0xFF, 0xFF};
        vertex.uvs[0] = {vertex.uvs[0].u * kColumns, vertex.uvs[0].v * kRows};
    }
    return out;
}

bool isFlame(const Mesh& mesh) {
    if (!mesh.hasColors[0] || mesh.vertices.empty()) {
        return false;
    }
    const auto [red, green, size, layer] = mesh.vertices.front().colors[0];
    return red == kMarkRed && (green == kMarkGreen || green == kHaloGreen);
}

Bytes flameAnimation() { return rollingAnimation(kFire, kFilmLength); }

}  // namespace stagekit
