#include <algorithm>
#include <array>
#include <ranges>
#include <set>
#include <utility>

#include "courage/stage/stage.hpp"
#include "stagekit/utility/lists.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kMaxMeshVertices = 60000;
constexpr std::size_t kMostPoints = 65536;

void append(const std::vector<Vertex>& source, const Matrix& matrix, std::vector<Vertex>& out) {
    const std::size_t first = out.size();
    for (Vertex vertex : source) {
        vertex.position = matrix.point(vertex.position);
        vertex.normal = normalized(matrix.normal(vertex.normal));
        out.push_back(vertex);
    }
    if (matrix.mirrored()) {
        for (std::size_t at = first; at + 2 < out.size(); at += 3) {
            std::swap(out[at + 1], out[at + 2]);
        }
    }
}

std::size_t countPoints(const Model& model) {
    std::set<std::array<float, 3>> points;
    for (const Mesh& mesh : model.meshes) {
        for (const auto& [x, y, z] : mesh.vertices | std::views::transform(&Vertex::position)) {
            points.insert({x, y, z});
        }
    }
    return points.size();
}

}  // namespace

Mesh& ModelBatch::meshFor(const Mesh& like, std::size_t material) {
    for (Mesh& mesh : model_.meshes) {
        if (mesh.material == material && mesh.hasNormals == like.hasNormals &&
            mesh.hasColors == like.hasColors && mesh.hasUvs == like.hasUvs &&
            mesh.vertices.size() + like.vertices.size() <= kMaxMeshVertices) {
            return mesh;
        }
    }
    Mesh mesh = like;
    mesh.material = material;
    mesh.vertices.clear();
    model_.meshes.push_back(std::move(mesh));
    return model_.meshes.back();
}

bool ModelBatch::fits(const Model& model) const {
    return points_ + countPoints(model) <= kMostPoints;
}

void ModelBatch::add(const Model& source, const Matrix& matrix) {
    points_ += countPoints(source);
    std::map<std::size_t, std::size_t> textures;
    for (const Mesh& mesh : source.meshes) {
        if (mesh.vertices.empty()) {
            continue;
        }
        Material material = source.materials.at(mesh.material);
        for (auto& slot : material.textures) {
            if (!slot) {
                continue;
            }
            const auto [found, added] = textures.try_emplace(*slot, 0);
            if (added) {
                found->second = findOrAdd(model_.textures, source.textures.at(*slot));
            }
            slot = found->second;
        }
        Mesh& target = meshFor(mesh, findOrAdd(model_.materials, material));
        append(mesh.vertices, matrix, target.vertices);
    }
}

}  // namespace stagekit
