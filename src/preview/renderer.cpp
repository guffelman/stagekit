#include "stagekit/preview/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "stagekit/formats/material_fields.hpp"

namespace stagekit::preview {
namespace {

constexpr float kNearPlane = 5;
constexpr float kBrightness = 1.7F;
constexpr Color kUntextured{200, 200, 200, 255};
const Vec3 kSun = normalized({0.4F, 0.8F, 0.45F});
constexpr float kShadowLight = 0.6F;
constexpr float kSunLight = 0.4F;
constexpr float kFramingYaw = 35;
constexpr float kFramingPitch = 25;
constexpr float kFramingDistance = 2.6F;
constexpr float kAboveWidth = 0.8F;
constexpr float kAboveDepth = 1.45F;
constexpr float kEyeHeight = 170;
constexpr float kBehind = 500;
constexpr float kDepthBias = 1.0005F;
constexpr float kAdditiveScale = 0.25F;
constexpr std::uint8_t kClamp = 0;
constexpr std::uint8_t kMirror = 2;
constexpr std::uint8_t kModeBlend = 1;
constexpr std::uint8_t kFactorOne = 1;

int wrapTexel(float coordinate, int size, std::uint8_t mode) {
    if (!std::isfinite(coordinate)) {
        return 0;
    }
    if (mode == kClamp) {
        return std::min(
            static_cast<int>(std::clamp(coordinate, 0.0F, 1.0F) * static_cast<float>(size)),
            size - 1);
    }
    const int period = mode == kMirror ? size * 2 : size;
    const float turns = mode == kMirror ? coordinate / 2 : coordinate;
    const int value = std::min(
        static_cast<int>((turns - std::floor(turns)) * static_cast<float>(period)), period - 1);
    return value < size ? value : period - 1 - value;
}

float edge(const Vec3& a, const Vec3& b, float x, float y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

int clampPixel(float value, int size) {
    return static_cast<int>(std::clamp(value, 0.0F, static_cast<float>(size - 1)));
}

float toUnit(std::uint8_t value) { return static_cast<float>(value) / 255; }

std::uint8_t scaleChannel(std::uint8_t value, float amount) {
    return static_cast<std::uint8_t>(
        std::fmin(std::fmax(static_cast<float>(value) * amount, 0.0F), 255.0F));
}

}  // namespace

Camera Camera::framing(const Bounds& bounds) {
    const float radius = std::max(1.0F, length(bounds.size()) / 2);
    const Vec3 back = Placement{{}, {-kFramingPitch, kFramingYaw, 0}}.matrix().direction({0, 0, 1});
    Camera camera;
    camera.target = bounds.center();
    camera.fovY = 45;
    camera.eye = camera.target + back * (radius * kFramingDistance);
    return camera;
}

Camera Camera::above(const Bounds& bounds) {
    const Vec3 size = bounds.size();
    Camera camera;
    camera.target = bounds.center();
    camera.fovY = 40;
    camera.eye =
        camera.target + Vec3{0, size.y / 2 + std::max(size.x * kAboveWidth, size.z * kAboveDepth),
                             0.01F * std::max(size.z, 1.0F)};
    return camera;
}

Camera Camera::behind(const Spawn& spawn) {
    const Vec3 ahead = Placement{{}, {0, spawn.yaw, 0}}.matrix().direction({0, 0, 1});
    Camera camera;
    camera.eye = spawn.position + ahead * -kBehind + Vec3{0, kEyeHeight * 1.6F, 0};
    camera.target = spawn.position + ahead * kBehind + Vec3{0, kEyeHeight, 0};
    return camera;
}

Renderer::Renderer(int width, int height, const Camera& camera, const Color& behind)
    : image_(width, height, behind),
      depth_(image_.pixels.size(), std::numeric_limits<float>::infinity()),
      eye_(camera.eye),
      forward_(normalized(camera.target - camera.eye)),
      focal_(static_cast<float>(height) / 2 /
             std::tan(camera.fovY * std::numbers::pi_v<float> / 360)) {
    right_ = normalized(cross(forward_, {0, 1, 0}));
    up_ = cross(right_, forward_);
}

Renderer::Blend Renderer::blendOf(const Material& material) {
    if (material.byte(field::kBlend, 0) != kModeBlend) {
        return Blend::None;
    }
    return material.byte(field::kBlend, 2) == kFactorOne ? Blend::Additive : Blend::Alpha;
}

Color Renderer::blended(const Color& below, const Color& above, float alpha, Blend blend) {
    if (blend == Blend::None) {
        return above;
    }
    const float strength =
        std::clamp(blend == Blend::Additive ? alpha * kAdditiveScale : alpha, 0.0F, 1.0F);
    const float kept = blend == Blend::Additive ? 1.0F : 1 - strength;
    Color out{0, 0, 0, 255};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        out[channel] = static_cast<std::uint8_t>(
            std::min(255.0F, static_cast<float>(below[channel]) * kept +
                                 static_cast<float>(above[channel]) * strength));
    }
    return out;
}

Renderer::ViewVertex Renderer::toView(const Vertex& vertex, bool lit, bool colored) const {
    const Vec3 offset = vertex.position - eye_;
    Vec3 light{1, 1, 1};
    float alpha = 1;
    if (colored) {
        const auto& [red, green, blue, opacity] = vertex.colors[0];
        light = Vec3{toUnit(red), toUnit(green), toUnit(blue)} * kBrightness;
        alpha = toUnit(opacity);
    }
    if (lit) {
        light = light * (kShadowLight + kSunLight * std::max(0.0F, dot(vertex.normal, kSun)));
    }
    return {{dot(offset, right_), dot(offset, up_), dot(offset, forward_)},
            vertex.uvs[0],
            light,
            alpha};
}

void Renderer::draw(const Model& model) {
    std::vector<Image> textures;
    for (const Texture& texture : model.textures) {
        textures.push_back(Image::decode(texture));
    }
    const Image blank(1, 1, kUntextured);
    std::vector<const Mesh*> order;
    for (const Mesh& mesh : model.meshes) {
        order.push_back(&mesh);
    }
    std::ranges::stable_sort(
        order, {}, [&](const Mesh* mesh) { return blendOf(model.materials.at(mesh->material)); });
    for (const Mesh* const mesh : order) {
        const Material& material = model.materials.at(mesh->material);
        const auto slot = material.baseTexture();
        Paint paint{&blank, {}, blendOf(material)};
        if (slot && mesh->hasUvs[0]) {
            const Texture& texture = model.textures.at(*slot);
            paint.texture = &textures[*slot];
            paint.wrap = {texture.wrapS(), texture.wrapT()};
        }
        for (std::size_t at = 0; at + 2 < mesh->vertices.size(); at += 3) {
            std::array<ViewVertex, 3> corners;
            for (std::size_t index = 0; index < 3; ++index) {
                corners[index] =
                    toView(mesh->vertices[at + index], mesh->hasNormals, mesh->hasColors[0]);
            }
            clip(corners, paint);
        }
    }
}

void Renderer::clip(const std::array<ViewVertex, 3>& corners, const Paint& paint) {
    std::array<ViewVertex, 4> kept;
    std::size_t count = 0;
    for (std::size_t index = 0; index < 3; ++index) {
        const ViewVertex& a = corners[index];
        const ViewVertex& b = corners[(index + 1) % 3];
        if (a.view.z >= kNearPlane) {
            kept[count++] = a;
        }
        if ((a.view.z >= kNearPlane) != (b.view.z >= kNearPlane)) {
            const float t = (kNearPlane - a.view.z) / (b.view.z - a.view.z);
            kept[count++] = {a.view + (b.view - a.view) * t,
                             {a.uv.u + (b.uv.u - a.uv.u) * t, a.uv.v + (b.uv.v - a.uv.v) * t},
                             a.light + (b.light - a.light) * t,
                             a.alpha + (b.alpha - a.alpha) * t};
        }
    }
    for (std::size_t index = 1; index + 1 < count; ++index) {
        fill({kept[0], kept[index], kept[index + 1]}, paint);
    }
}

Vec3 Renderer::toScreen(const Vec3& view) const {
    const float inverse = 1 / view.z;
    return {static_cast<float>(image_.width) / 2 + view.x * focal_ * inverse,
            static_cast<float>(image_.height) / 2 - view.y * focal_ * inverse, inverse};
}

void Renderer::fill(const std::array<ViewVertex, 3>& corners, const Paint& paint) {
    const Vec3 p = toScreen(corners[0].view);
    const Vec3 q = toScreen(corners[1].view);
    const Vec3 r = toScreen(corners[2].view);
    const float area = edge(p, q, r.x, r.y);
    if (!(std::abs(area) >= 1e-6F)) {
        return;
    }
    const int left = clampPixel(std::floor(std::min({p.x, q.x, r.x})), image_.width);
    const int right = clampPixel(std::ceil(std::max({p.x, q.x, r.x})), image_.width);
    const int top = clampPixel(std::floor(std::min({p.y, q.y, r.y})), image_.height);
    const int bottom = clampPixel(std::ceil(std::max({p.y, q.y, r.y})), image_.height);
    for (int y = top; y <= bottom; ++y) {
        const float py = static_cast<float>(y) + 0.5F;
        for (int x = left; x <= right; ++x) {
            const float px = static_cast<float>(x) + 0.5F;
            const float a = edge(q, r, px, py) / area;
            const float b = edge(r, p, px, py) / area;
            const float c = 1 - a - b;
            if (a >= 0 && b >= 0 && c >= 0) {
                const float depth = 1 / (a * p.z + b * q.z + c * r.z);
                shade(x, y, depth,
                      interpolate(corners, {a * p.z * depth, b * q.z * depth, c * r.z * depth}),
                      paint);
            }
        }
    }
}

Renderer::ViewVertex Renderer::interpolate(const std::array<ViewVertex, 3>& corners,
                                           const Vec3& weights) {
    const auto& [a, b, c] = corners;
    return {{},
            {a.uv.u * weights.x + b.uv.u * weights.y + c.uv.u * weights.z,
             a.uv.v * weights.x + b.uv.v * weights.y + c.uv.v * weights.z},
            a.light * weights.x + b.light * weights.y + c.light * weights.z,
            a.alpha * weights.x + b.alpha * weights.y + c.alpha * weights.z};
}

void Renderer::shade(int x, int y, float depth, const ViewVertex& point, const Paint& paint) {
    const Image& texture = *paint.texture;
    const bool solid = paint.blend == Blend::None;
    float& nearest = depth_[static_cast<std::size_t>(y * image_.width + x)];
    const bool hidden = solid ? depth >= nearest : depth > nearest * kDepthBias;
    if (hidden) {
        return;
    }
    const Color& texel = texture.at(wrapTexel(point.uv.u, texture.width, paint.wrap[0]),
                                    wrapTexel(point.uv.v, texture.height, paint.wrap[1]));
    if (solid) {
        if (texel[3] < kAlphaCutoff) {
            return;
        }
        nearest = depth;
    }
    const Color lit{scaleChannel(texel[0], point.light.x), scaleChannel(texel[1], point.light.y),
                    scaleChannel(texel[2], point.light.z), 255};
    image_.at(x, y) = blended(image_.at(x, y), lit,
                              point.alpha * static_cast<float>(texel[3]) / 255, paint.blend);
}

Image renderCutout(const Model& model, int width, int height) {
    Renderer renderer(width, height, Camera::framing(model.bounds()), {0, 0, 0, 0});
    renderer.draw(model);
    return renderer.image();
}

Image render(const Model& model, int width, int height) {
    Renderer renderer(width, height, Camera::framing(model.bounds()));
    renderer.draw(model);
    return renderer.image();
}

Image render(const Room& room, int width, int height, const Camera& camera) {
    Renderer renderer(width, height, camera);
    for (const ModelBatch& batch : room.models()) {
        renderer.draw(batch.model());
    }
    return renderer.image();
}

}  // namespace stagekit::preview
