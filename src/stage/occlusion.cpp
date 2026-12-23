#include "stagekit/stage/occlusion.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <tuple>
#include <vector>

#include "stage/bvh.hpp"
#include "utility/parallel.hpp"

namespace stagekit {
namespace {

constexpr int kRays = 64;
constexpr float kReach = 1800;
constexpr float kDarkest = 0.4F;
constexpr float kRayOffset = 6;
constexpr float kShadeCurve = 0.8F;

std::vector<Vec3> skyRays() {
    std::vector<Vec3> out;
    for (int index = 0; index < kRays; ++index) {
        const float height = (static_cast<float>(index) + 0.5F) / kRays;
        const float angle =
            static_cast<float>(index) * std::numbers::pi_v<float> * (3 - std::sqrt(5.0F));
        const float radius = std::sqrt(height);
        out.push_back({radius * std::cos(angle), std::sqrt(1 - height), radius * std::sin(angle)});
    }
    return out;
}

float skyVisibility(const Bvh& tree, const Vec3& point, const Vec3& normal,
                    const std::vector<Vec3>& rays) {
    const Vec3 aside =
        normalized(std::abs(normal.y) < 0.9F ? cross(normal, {0, 1, 0}) : cross(normal, {1, 0, 0}));
    const Vec3 ahead = cross(aside, normal);
    const Vec3 from = point + normal * kRayOffset;
    float total = 0;
    for (const Vec3& ray : rays) {
        total += tree.visibility(from, aside * ray.x + normal * ray.y + ahead * ray.z, kReach);
    }
    return total / static_cast<float>(rays.size());
}

struct Sample {
    Vec3 point;
    Vec3 normal;
    float light = 1;
};

using SampleKey = std::tuple<float, float, float, float, float, float>;

void castRays(const Bvh& tree, std::vector<Sample>& samples) {
    const std::vector<Vec3> rays = skyRays();
    forEachInParallel(samples.size(), [&](std::size_t index) {
        Sample& sample = samples[index];
        sample.light = skyVisibility(tree, sample.point, sample.normal, rays);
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
