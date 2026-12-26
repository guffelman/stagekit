#include "stage/lightmap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <tuple>
#include <utility>

namespace stagekit {
namespace {

constexpr float kSamePlane = 0.996F;
constexpr float kFlatness = 6;
constexpr float kWidestPart = 2400;
constexpr float kSmallestArea = 22000;
constexpr float kSmallestTriangle = 1500;
constexpr int kBorder = 2;
constexpr int kSheetWidth = 1024;
constexpr int kTallestSheet = 1024;
constexpr float kCoarser = 1.12F;
constexpr float kCoarsest = 400;

using PointKey = std::tuple<int, int, int>;

PointKey keyOf(const Vec3& point) {
    const auto rounded = [](float value) { return static_cast<int>(std::lround(value * 4)); };
    return {rounded(point.x), rounded(point.y), rounded(point.z)};
}

struct Face {
    Vec3 normal;
    float area = 0;
};

Face faceOf(const Mesh& mesh, std::size_t first) {
    const Vec3& a = mesh.vertices[first].position;
    const Vec3 out =
        cross(mesh.vertices[first + 2].position - a, mesh.vertices[first + 1].position - a);
    const float size = length(out);
    return {size > 0 ? out * (1 / size) : out, size / 2};
}

struct Span {
    float low = std::numeric_limits<float>::max();
    float high = std::numeric_limits<float>::lowest();

    void add(float value) {
        low = std::min(low, value);
        high = std::max(high, value);
    }
    [[nodiscard]] float size() const { return high - low; }
};

class PartFinder {
public:
    explicit PartFinder(const Mesh& mesh) : mesh_(mesh), taken_(mesh.vertices.size() / 3) {
        for (std::size_t at = 0; at + 2 < mesh.vertices.size(); at += 3) {
            faces_.push_back(faceOf(mesh, at));
            for (std::size_t corner = at; corner < at + 3; ++corner) {
                around_[keyOf(mesh.vertices[corner].position)].push_back(at / 3);
            }
        }
    }

    std::vector<FlatPart> find(std::size_t index) {
        std::vector<FlatPart> out;
        for (std::size_t seed = 0; seed < faces_.size(); ++seed) {
            if (taken_[seed] || faces_[seed].area == 0) {
                continue;
            }
            FlatPart part = grown(seed);
            part.mesh = index;
            if (isWorthIt(part)) {
                out.push_back(std::move(part));
            }
        }
        return out;
    }

private:
    FlatPart grown(std::size_t seed) {
        FlatPart out;
        out.normal = faces_[seed].normal;
        out.across = normalized(std::abs(out.normal.y) < 0.9F ? cross({0, 1, 0}, out.normal)
                                                              : cross(out.normal, {0, 0, 1}));
        out.down = cross(out.normal, out.across);
        const Vec3 start = mesh_.vertices[seed * 3].position;
        Span wide;
        Span tall;
        std::vector<std::size_t> open{seed};
        taken_[seed] = true;
        while (!open.empty()) {
            const std::size_t face = open.back();
            open.pop_back();
            Span nextWide = wide;
            Span nextTall = tall;
            for (std::size_t corner = face * 3; corner < face * 3 + 3; ++corner) {
                const Vec3 away = mesh_.vertices[corner].position - start;
                nextWide.add(dot(away, out.across));
                nextTall.add(dot(away, out.down));
            }
            if (std::max(nextWide.size(), nextTall.size()) > kWidestPart) {
                taken_[face] = false;
                continue;
            }
            wide = nextWide;
            tall = nextTall;
            out.triangles.push_back(face * 3);
            addNeighbors(face, out, start, open);
        }
        out.origin = start + out.across * wide.low + out.down * tall.low;
        out.wide = wide.size();
        out.tall = tall.size();
        return out;
    }

    void addNeighbors(std::size_t face, const FlatPart& part, const Vec3& start,
                      std::vector<std::size_t>& open) {
        for (std::size_t corner = face * 3; corner < face * 3 + 3; ++corner) {
            const Vec3& point = mesh_.vertices[corner].position;
            for (const std::size_t near : around_.at(keyOf(point))) {
                if (!taken_[near] && dot(faces_[near].normal, part.normal) > kSamePlane &&
                    std::abs(dot(point - start, part.normal)) < kFlatness) {
                    taken_[near] = true;
                    open.push_back(near);
                }
            }
        }
    }

    [[nodiscard]] bool isWorthIt(const FlatPart& part) const {
        const float area = std::accumulate(
            part.triangles.begin(), part.triangles.end(), 0.0F,
            [&](float total, std::size_t first) { return total + faces_[first / 3].area; });
        return area > kSmallestArea &&
               area / static_cast<float>(part.triangles.size()) > kSmallestTriangle;
    }

    const Mesh& mesh_;
    std::vector<bool> taken_;
    std::vector<Face> faces_;
    std::map<PointKey, std::vector<std::size_t>> around_;
};

bool place(std::vector<FlatPart>& parts, float texel, int& tall) {
    int x = kBlankCorner;
    int y = 0;
    int row = kBlankCorner;
    for (FlatPart& part : parts) {
        part.width = static_cast<int>(std::ceil(part.wide / texel)) + 2 * kBorder;
        part.height = static_cast<int>(std::ceil(part.tall / texel)) + 2 * kBorder;
        if (part.width > kSheetWidth) {
            return false;
        }
        if (x + part.width > kSheetWidth) {
            x = 0;
            y += row;
            row = 0;
        }
        part.left = x;
        part.top = y;
        x += part.width;
        row = std::max(row, part.height);
        if (y + row > kTallestSheet) {
            return false;
        }
    }
    tall = y + row;
    return true;
}

struct Weights {
    float a;
    float b;
    float c;

    [[nodiscard]] float outside() const { return -std::min({a, b, c, 0.0F}); }
};

Weights weightsAt(const std::array<Vec2, 3>& corners, float x, float y) {
    const auto& [a, b, c] = corners;
    const float size = (b.u - a.u) * (c.v - a.v) - (c.u - a.u) * (b.v - a.v);
    const float second = ((x - a.u) * (c.v - a.v) - (c.u - a.u) * (y - a.v)) / size;
    const float third = ((b.u - a.u) * (y - a.v) - (x - a.u) * (b.v - a.v)) / size;
    return {1 - second - third, second, third};
}

Vec3 paintOf(const Vertex& vertex) {
    const Color& color = vertex.colors[0];
    return Vec3{static_cast<float>(color[0]), static_cast<float>(color[1]),
                static_cast<float>(color[2])} *
           (1.0F / 255);
}

}  // namespace

std::vector<FlatPart> findFlatParts(const Mesh& mesh, std::size_t index) {
    return PartFinder(mesh).find(index);
}

std::optional<LightSheet> laidOut(std::vector<FlatPart> parts, float texel) {
    if (parts.empty()) {
        return std::nullopt;
    }
    std::ranges::sort(parts, std::greater{}, &FlatPart::tall);
    LightSheet out;
    while (!place(parts, texel, out.height)) {
        texel *= kCoarser;
        if (texel > kCoarsest) {
            return std::nullopt;
        }
    }
    out.width = kSheetWidth;
    out.height = (out.height + 3) / 4 * 4;
    out.texel = texel;
    out.parts = std::move(parts);
    return out;
}

Vec2 LightSheet::uv(const FlatPart& part, const Vec3& point) const {
    const Vec3 away = point - part.origin;
    return {(static_cast<float>(part.left + kBorder) + dot(away, part.across) / texel) /
                static_cast<float>(width),
            (static_cast<float>(part.top + kBorder) + dot(away, part.down) / texel) /
                static_cast<float>(height)};
}

std::vector<Texel> LightSheet::texels(const Model& model, const FlatPart& part) const {
    const Mesh& mesh = model.meshes[part.mesh];
    const auto count = static_cast<std::size_t>(part.width) * static_cast<std::size_t>(part.height);
    std::vector<float> nearest(count, std::numeric_limits<float>::max());
    std::vector<Texel> found(count);
    for (const std::size_t first : part.triangles) {
        std::array<Vec2, 3> corners;
        Span across;
        Span down;
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            const Vec3 away = mesh.vertices[first + corner].position - part.origin;
            corners[corner] = {dot(away, part.across) / texel + kBorder,
                               dot(away, part.down) / texel + kBorder};
            across.add(corners[corner].u);
            down.add(corners[corner].v);
        }
        const float reach = std::max({across.size(), down.size(), 1.0F});
        const int right = std::min(part.width - 1, static_cast<int>(across.high) + kBorder);
        const int bottom = std::min(part.height - 1, static_cast<int>(down.high) + kBorder);
        for (int y = std::max(0, static_cast<int>(down.low) - kBorder); y <= bottom; ++y) {
            for (int x = std::max(0, static_cast<int>(across.low) - kBorder); x <= right; ++x) {
                const Weights at =
                    weightsAt(corners, static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F);
                const float outside = at.outside() * reach;
                const auto slot = static_cast<std::size_t>(y * part.width + x);
                if (!(outside < nearest[slot])) {
                    continue;
                }
                nearest[slot] = outside;
                const auto blend = [&](const auto& value) {
                    return value(mesh.vertices[first]) * at.a +
                           value(mesh.vertices[first + 1]) * at.b +
                           value(mesh.vertices[first + 2]) * at.c;
                };
                found[slot] = {part.left + x, part.top + y,
                               blend([](const Vertex& vertex) { return vertex.position; }),
                               part.normal, blend(paintOf)};
            }
        }
    }
    std::vector<Texel> out;
    for (std::size_t slot = 0; slot < count; ++slot) {
        if (nearest[slot] <= kBorder + 1) {
            out.push_back(found[slot]);
        }
    }
    return out;
}

}  // namespace stagekit
