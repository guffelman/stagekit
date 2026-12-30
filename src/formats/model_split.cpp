#include <algorithm>
#include <array>
#include <map>
#include <numeric>
#include <optional>
#include <utility>

#include "formats/shape_writer.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kCorners = 3;

class ModelPart {
public:
    explicit ModelPart(const Model& whole) : whole_(&whole) { out_.skeleton = whole.skeleton; }

    [[nodiscard]] bool isFull() const {
        const auto isFullPool = [](const model::VertexPool& pool) {
            return pool.count() + kCorners > model::VertexPool::kMost;
        };
        return std::ranges::any_of(pools_, isFullPool);
    }

    [[nodiscard]] bool canOpen() const {
        return out_.meshes.size() < Model::kMaxMeshes && !isFull();
    }

    void open(const Mesh& like) {
        Mesh& mesh = out_.meshes.emplace_back(like);
        mesh.vertices.clear();
        mesh.matrixIndices.clear();
        mesh.material = materialOf(like.material);
        mesh.shape = out_.meshes.size() - 1;
        attributes_ = model::vertexAttributes(like);
    }

    void add(const Mesh& from, std::size_t first) {
        Mesh& mesh = out_.meshes.back();
        for (std::size_t corner = first; corner < first + kCorners; ++corner) {
            const Vertex& vertex = mesh.vertices.emplace_back(from.vertices[corner]);
            const std::uint16_t matrix =
                mesh.matrixIndices.emplace_back(from.matrixIndices[corner]);
            for (const std::uint32_t id : attributes_) {
                pools_[id].add(model::attributeValue(vertex, matrix, id));
            }
        }
    }

    Model take() { return std::move(out_); }

private:
    std::size_t materialOf(std::size_t material) {
        const auto [found, added] = materials_.try_emplace(material, out_.materials.size());
        if (added) {
            Material& own = out_.materials.emplace_back(whole_->materials.at(material));
            for (auto& slot : own.textures) {
                slot = slot ? std::optional(textureOf(*slot)) : std::nullopt;
            }
        }
        return found->second;
    }

    std::size_t textureOf(std::size_t texture) {
        const auto [found, added] = textures_.try_emplace(texture, out_.textures.size());
        if (added) {
            out_.textures.push_back(whole_->textures.at(texture));
        }
        return found->second;
    }

    const Model* whole_;
    Model out_;
    std::array<model::VertexPool, model::attribute::kCount> pools_;
    std::vector<std::uint32_t> attributes_;
    std::map<std::size_t, std::size_t> materials_;
    std::map<std::size_t, std::size_t> textures_;
};

}  // namespace

std::vector<Model> Model::splitSkinned() const {
    std::vector<Model> out;
    ModelPart part(*this);
    std::vector<std::size_t> order(meshes.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::stable_sort(
        order, {}, [this](std::size_t at) { return materials.at(meshes[at].material).textures; });
    for (const std::size_t at : order) {
        const Mesh& mesh = meshes[at];
        if (!part.canOpen()) {
            out.push_back(std::exchange(part, ModelPart(*this)).take());
        }
        part.open(mesh);
        for (std::size_t first = 0; first + 2 < mesh.vertices.size(); first += kCorners) {
            if (part.isFull()) {
                out.push_back(std::exchange(part, ModelPart(*this)).take());
                part.open(mesh);
            }
            part.add(mesh, first);
        }
    }
    if (out.empty()) {
        return {*this};
    }
    out.push_back(part.take());
    return out;
}

}  // namespace stagekit
