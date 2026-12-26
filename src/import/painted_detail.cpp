#include "stagekit/import/painted_detail.hpp"

#include <algorithm>
#include <cmath>

#include "stagekit/utility/numbers.hpp"

namespace stagekit::importer {
namespace {

constexpr float kDullShine = 8;
constexpr float kSharpShine = 64;
constexpr float kShineStrength = 0.5F;
constexpr float kMetalShade = 0.25F;

float share(std::uint8_t value) { return static_cast<float>(value) / 255; }

struct Spot {
    Vec3 normal{0, 0, 1};
    float crevice = 1;
    float gloss = 0;
    float metal = 0;
};

Vec3 readNormal(const Color& pixel, float bumps) {
    return normalized({(share(pixel[0]) * 2 - 1) * bumps, (share(pixel[1]) * 2 - 1) * bumps,
                       std::max(share(pixel[2]) * 2 - 1, 0.01F)});
}

float shineOf(const Vec3& normal, const Vec3& glance, float gloss) {
    const float power = std::lerp(kDullShine, kSharpShine, gloss);
    const float facing = std::pow(std::max(dot(normal, glance), 0.0F), power);
    return gloss * kShineStrength * (facing - std::pow(glance.z, power));
}

Color paint(const Color& color, const Spot& spot) {
    static const Vec3 light = normalized({-0.35F, 0.55F, 0.75F});
    static const Vec3 glance = normalized(light + Vec3{0, 0, 1});
    const float relief = std::max(dot(spot.normal, light) / light.z, 0.0F);
    const float shade =
        std::pow(relief, 1 + spot.metal) * spot.crevice * (1 - kMetalShade * spot.metal);
    const float shine = shineOf(spot.normal, glance, spot.gloss) * spot.crevice;
    Color out = color;
    for (std::size_t channel = 0; channel < 3; ++channel) {
        const float own = share(color[channel]);
        out[channel] = toByte(own * shade + shine * std::lerp(1.0F, own, spot.metal));
    }
    return out;
}

}  // namespace

Image paintDetail(const std::optional<Image>& color, SurfaceDetail detail) {
    int width = 0;
    int height = 0;
    for (const std::optional<Image>* image :
         {&color, &std::as_const(detail.normals), &std::as_const(detail.crevices),
          &std::as_const(detail.gloss)}) {
        if (*image) {
            width = std::max(width, (*image)->width);
            height = std::max(height, (*image)->height);
        }
    }
    for (std::optional<Image>* image : {&detail.normals, &detail.crevices, &detail.gloss}) {
        if (*image) {
            *image = (*image)->scaled(width, height);
        }
    }
    Image out = color ? color->scaled(width, height) : Image(width, height, {255, 255, 255, 255});
    for (std::size_t at = 0; at < out.pixels.size(); ++at) {
        Spot spot{.gloss = 1 - detail.roughness, .metal = detail.metal};
        if (detail.normals) {
            spot.normal = readNormal(detail.normals->pixels[at], detail.bumps);
        }
        if (detail.crevices) {
            spot.crevice = std::lerp(1.0F, share(detail.crevices->pixels[at][0]), detail.depth);
        }
        if (detail.gloss) {
            const Color& pixel = detail.gloss->pixels[at];
            spot.gloss = 1 - share(pixel[1]) * detail.roughness;
            spot.metal = share(pixel[2]) * detail.metal;
        }
        out.pixels[at] = paint(out.pixels[at], spot);
    }
    return out;
}

}  // namespace stagekit::importer
