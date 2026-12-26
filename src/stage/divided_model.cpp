#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include "stage/lit_material.hpp"
#include "stagekit/stage/baked_light.hpp"

namespace stagekit {
namespace {

Color middle(const Color& a, const Color& b) {
    Color out{};
    std::ranges::transform(a, b, out.begin(), [](std::uint8_t left, std::uint8_t right) {
        return static_cast<std::uint8_t>((left + right) / 2);
    });
    return out;
}

Vertex middle(const Vertex& a, const Vertex& b) {
    Vertex out;
    out.position = (a.position + b.position) * 0.5F;
    out.normal = normalized(a.normal + b.normal);
    for (std::size_t set = 0; set < out.colors.size(); ++set) {
        out.colors[set] = middle(a.colors[set], b.colors[set]);
    }
    for (std::size_t set = 0; set < out.uvs.size(); ++set) {
        out.uvs[set] = {(a.uvs[set].u + b.uvs[set].u) / 2, (a.uvs[set].v + b.uvs[set].v) / 2};
    }
    return out;
}

class Divider {
public:
    Divider(const Matrix& matrix, float longest) : matrix_(matrix), longest_(longest) {}

    void add(const Vertex& a, const Vertex& b, const Vertex& c) {
        const std::array<float, 3> sides{side(a, b), side(b, c), side(c, a)};
        const auto widest = std::ranges::max_element(sides);
        if (*widest <= longest_) {
            out_.insert(out_.end(), {a, b, c});
            return;
        }
        switch (widest - sides.begin()) {
            case 0: return split(a, b, c);
            case 1: return split(b, c, a);
            default: return split(c, a, b);
        }
    }

    [[nodiscard]] std::vector<Vertex> take() { return std::move(out_); }

private:
    [[nodiscard]] float side(const Vertex& a, const Vertex& b) const {
        return length(matrix_.direction(b.position - a.position));
    }

    void split(const Vertex& a, const Vertex& b, const Vertex& c) {
        const Vertex half = middle(a, b);
        add(a, half, c);
        add(half, b, c);
    }

    const Matrix& matrix_;
    float longest_;
    std::vector<Vertex> out_;
};

}  // namespace

Model divided(const Model& model, const Matrix& matrix, float longestEdge) {
    Model out = model;
    for (Mesh& mesh : out.meshes) {
        if (!isLit(model.materials.at(mesh.material))) {
            continue;
        }
        Divider divider(matrix, longestEdge);
        for (std::size_t at = 0; at + 2 < mesh.vertices.size(); at += 3) {
            divider.add(mesh.vertices[at], mesh.vertices[at + 1], mesh.vertices[at + 2]);
        }
        mesh.vertices = divider.take();
    }
    return out;
}

}  // namespace stagekit
