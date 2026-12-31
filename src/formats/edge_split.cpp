#include "stagekit/formats/edge_split.hpp"

#include <algorithm>
#include <array>
#include <numeric>
#include <optional>
#include <utility>

#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

constexpr std::uint32_t kCorners = 3;

struct Corner {
    Vertex vertex;
    std::uint16_t matrix = 0;
};

struct Triangle {
    std::size_t mesh = 0;
    std::array<Corner, kCorners> corners;
    std::optional<std::uint32_t> next;
};

Vertex halfway(const Vertex& a, const Vertex& b) {
    Vertex out;
    out.position = (a.position + b.position) * 0.5F;
    const Vec3 normal = a.normal + b.normal;
    out.normal = length(normal) > 0 ? normalized(normal) : a.normal;
    for (std::size_t set = 0; set < kColorSets; ++set) {
        for (std::size_t part = 0; part < kColorChannels; ++part) {
            out.colors[set][part] =
                static_cast<std::uint8_t>((a.colors[set][part] + b.colors[set][part] + 1) / 2);
        }
    }
    for (std::size_t set = 0; set < kUvSets; ++set) {
        out.uvs[set] = {(a.uvs[set].u + b.uvs[set].u) / 2, (a.uvs[set].v + b.uvs[set].v) / 2};
    }
    return out;
}

class EdgeSplitter {
public:
    explicit EdgeSplitter(Model& model) : model_(model) {
        for (std::size_t mesh = 0; mesh < model.meshes.size(); ++mesh) {
            addTriangles(mesh);
        }
    }

    void split(std::uint32_t edge) {
        const std::uint32_t index = edge / kCorners;
        const std::uint32_t from = edge % kCorners;
        const std::uint32_t to = (from + 1) % kCorners;
        if (index >= triangles_.size()) {
            fail("triangle {} of {} cannot be split", index, triangles_.size());
        }
        Triangle second = triangles_[index];
        if (second.corners[from].matrix != second.corners[to].matrix) {
            fail("triangle {} cannot be split between corners that follow different bones", index);
        }
        const Corner middle{halfway(second.corners[from].vertex, second.corners[to].vertex),
                            second.corners[from].matrix};
        second.corners[from] = middle;
        triangles_[index].corners[to] = middle;
        triangles_[index].next = static_cast<std::uint32_t>(triangles_.size());
        triangles_.push_back(std::move(second));
    }

    TriangleIds finish() {
        TriangleIds out(model_.meshes.size());
        for (std::uint32_t first = 0; first < originals_; ++first) {
            for (std::optional index = first; index; index = triangles_[*index].next) {
                out[triangles_[*index].mesh].push_back(*index);
            }
        }
        for (std::size_t mesh = 0; mesh < out.size(); ++mesh) {
            writeBack(model_.meshes[mesh], out[mesh]);
        }
        return out;
    }

private:
    void addTriangles(std::size_t index) {
        const Mesh& mesh = model_.meshes[index];
        for (std::size_t first = 0; first + 2 < mesh.vertices.size(); first += kCorners) {
            Triangle& triangle = triangles_.emplace_back(index);
            for (std::size_t corner = 0; corner < kCorners; ++corner) {
                triangle.corners[corner] = {mesh.vertices[first + corner],
                                            mesh.matrixIndices.empty()
                                                ? std::uint16_t{0}
                                                : mesh.matrixIndices[first + corner]};
            }
        }
        originals_ = static_cast<std::uint32_t>(triangles_.size());
    }

    void writeBack(Mesh& mesh, const std::vector<std::uint32_t>& ids) const {
        const bool hasMatrices = !mesh.matrixIndices.empty();
        mesh.vertices.clear();
        mesh.matrixIndices.clear();
        for (const std::uint32_t id : ids) {
            for (const Corner& corner : triangles_[id].corners) {
                mesh.vertices.push_back(corner.vertex);
                if (hasMatrices) {
                    mesh.matrixIndices.push_back(corner.matrix);
                }
            }
        }
    }

    Model& model_;
    std::vector<Triangle> triangles_;
    std::uint32_t originals_ = 0;
};

TriangleIds idsOf(const Model& model) {
    TriangleIds out;
    std::uint32_t next = 0;
    for (const Mesh& mesh : model.meshes) {
        std::vector<std::uint32_t>& ids = out.emplace_back(mesh.vertices.size() / kCorners);
        std::iota(ids.begin(), ids.end(), next);
        next += static_cast<std::uint32_t>(ids.size());
    }
    return out;
}

}  // namespace

TriangleIds splitEdges(Model& model, std::span<const std::uint32_t> edges) {
    if (edges.empty()) {
        return idsOf(model);
    }
    EdgeSplitter splitter(model);
    for (const std::uint32_t edge : edges) {
        splitter.split(edge);
    }
    return splitter.finish();
}

void drawSolidFirst(Model& model, std::size_t material, std::size_t colorSet) {
    constexpr std::uint8_t kSolid = 0xFF;
    for (Mesh& mesh : model.meshes) {
        if (mesh.material != material) {
            continue;
        }
        const Mesh before = mesh;
        std::vector<std::size_t> firsts(mesh.vertices.size() / kCorners);
        std::ranges::generate(firsts, [next = std::size_t{0}]() mutable {
            return std::exchange(next, next + kCorners);
        });
        std::ranges::stable_partition(firsts, [&](std::size_t first) {
            return std::ranges::all_of(
                std::span(before.vertices).subspan(first, kCorners),
                [&](const Vertex& vertex) { return vertex.colors.at(colorSet)[3] == kSolid; });
        });
        for (std::size_t at = 0; at < firsts.size(); ++at) {
            for (std::size_t corner = 0; corner < kCorners; ++corner) {
                const std::size_t to = at * kCorners + corner;
                mesh.vertices[to] = before.vertices[firsts[at] + corner];
                if (!mesh.matrixIndices.empty()) {
                    mesh.matrixIndices[to] = before.matrixIndices[firsts[at] + corner];
                }
            }
        }
    }
}

}  // namespace stagekit
