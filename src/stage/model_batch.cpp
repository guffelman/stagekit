#include <algorithm>
#include <utility>

#include "stagekit/stage/stage.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kMaxMeshVertices = 60000;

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

template <typename T>
std::size_t findOrAdd(std::vector<T>& list, const T& item) {
    const auto index = static_cast<std::size_t>(std::ranges::find(list, item) - list.begin());
    if (index == list.size()) {
        list.push_back(item);
    }
    return index;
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

void ModelBatch::add(const Model& source, const Matrix& matrix) {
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
