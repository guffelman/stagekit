#include "courage/stage/barrier.hpp"

#include <algorithm>
#include <cmath>

#include "courage/stage/shapes.hpp"
#include "stagekit/formats/plain_material.hpp"
#include "stagekit/formats/texture_encoder.hpp"

namespace stagekit::shapes {
namespace {

constexpr float kWidth = 20;
constexpr int kTextureSize = 8;

float distanceTo(const Vec3& point, const Vec3& from, const Vec3& to) {
    const Vec3 way = to - from;
    const float size = dot(way, way);
    const float along = size > 0 ? std::clamp(dot(point - from, way) / size, 0.0F, 1.0F) : 0;
    return length(point - (from + way * along));
}

Vec3 sideAt(std::span<const Vec3> line, std::size_t index) {
    const Vec3& before = line[index > 0 ? index - 1 : 0];
    const Vec3& after = line[std::min(index + 1, line.size() - 1)];
    const float x = after.x - before.x;
    const float z = after.z - before.z;
    const float size = std::max(std::hypot(x, z), 1.0F);
    return {-z / size, 0, x / size};
}

std::vector<Vec3> outline(std::span<const Vec3> line) {
    std::vector<Vec3> out;
    for (std::size_t index = 0; index < line.size(); ++index) {
        out.push_back(line[index] + sideAt(line, index) * (kWidth / 2));
    }
    for (std::size_t index = line.size(); index-- > 0;) {
        out.push_back(line[index] - sideAt(line, index) * (kWidth / 2));
    }
    out.push_back(out.front());
    return out;
}

}  // namespace

std::vector<Vec3> simplify(std::span<const Vec3> line, float tolerance) {
    if (line.size() < 3) {
        return {line.begin(), line.end()};
    }
    std::size_t farthest = 0;
    float most = 0;
    for (std::size_t index = 1; index + 1 < line.size(); ++index) {
        const float distance = distanceTo(line[index], line.front(), line.back());
        if (distance > most) {
            most = distance;
            farthest = index;
        }
    }
    if (most <= tolerance) {
        return {line.front(), line.back()};
    }
    std::vector<Vec3> out = simplify(line.first(farthest + 1), tolerance);
    const std::vector<Vec3> rest = simplify(line.subspan(farthest), tolerance);
    out.insert(out.end(), rest.begin() + 1, rest.end());
    return out;
}

Model barrier(std::span<const Vec3> line, float height) {
    const Image clear(kTextureSize, kTextureSize, {255, 255, 255, 90});
    Look look{plainMaterial("barrier", {.alphaMode = AlphaMode::Blend}),
              {encodeTexture("clear", clear, {.format = TextureFormat::RGB5A3})}};
    look.material.textures[0] = 0;
    return wall(look, outline(line), height);
}

}  // namespace stagekit::shapes
