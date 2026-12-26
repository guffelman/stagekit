#include "courage/stage/occlusion.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <vector>

#include "stage/sky_rays.hpp"
#include "stagekit/utility/parallel.hpp"

namespace stagekit {
namespace {

constexpr int kRays = 64;
constexpr float kReach = 1800;
constexpr float kDarkest = 0.4F;
constexpr float kShadeCurve = 0.8F;

struct Sample {
    Vec3 point;
    Vec3 normal;
    float light = 1;
};

using SampleKey = std::tuple<float, float, float, float, float, float>;

void castRays(const Bvh& tree, std::vector<Sample>& samples) {
    const SkyRays rays(kRays, kReach);
    forEachInParallel(samples.size(), [&](std::size_t index) {
        Sample& sample = samples[index];
        sample.light = rays.openness(tree, sample.point, sample.normal);
    });
}

void darken(Color& color, float light) {
    for (std::size_t channel = 0; channel < 3; ++channel) {
        color[channel] = static_cast<std::uint8_t>(
            std::clamp(static_cast<float>(color[channel]) * light, 0.0F, 255.0F));
    }
}

}  // namespace

Occlusion::Occlusion() : tree_(std::make_unique<Bvh>()) {}
Occlusion::~Occlusion() = default;

void Occlusion::addOccluder(const Model& model, const Matrix& matrix, float opacity) {
    for (const Mesh& mesh : model.meshes) {
        for (std::size_t at = 0; at + 2 < mesh.vertices.size(); at += 3) {
            const Vec3 a = matrix.point(mesh.vertices[at].position);
            tree_->add({a, matrix.point(mesh.vertices[at + 1].position) - a,
                        matrix.point(mesh.vertices[at + 2].position) - a, opacity});
        }
    }
}

void Occlusion::bake(Model& model, const Matrix& matrix) {
    tree_->build();
    std::map<SampleKey, std::size_t> known;
    std::vector<Sample> samples;
    std::vector<std::pair<Vertex*, std::size_t>> vertices;
    for (Mesh& mesh : model.meshes) {
        mesh.hasColors[0] = true;
        for (Vertex& vertex : mesh.vertices) {
            const Vec3& p = vertex.position;
            const Vec3& n = vertex.normal;
            const auto [found, added] =
                known.try_emplace({p.x, p.y, p.z, n.x, n.y, n.z}, samples.size());
            if (added) {
                samples.push_back({matrix.point(p), normalized(matrix.normal(n))});
            }
            vertices.emplace_back(&vertex, found->second);
        }
    }
    castRays(*tree_, samples);
    for (const auto& [vertex, sample] : vertices) {
        const float light =
            kDarkest + (1 - kDarkest) * std::pow(samples[sample].light, kShadeCurve);
        darken(vertex->colors[0], light);
    }
}

}  // namespace stagekit
