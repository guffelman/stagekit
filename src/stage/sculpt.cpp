#include "stagekit/stage/sculpt.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <span>

namespace stagekit::shapes {
namespace {

using VertexFilter = std::function<bool(std::span<const Vertex, 3>)>;

void keepTriangles(Mesh& mesh, const VertexFilter& keep) {
    std::vector<Vertex> kept;
    for (std::size_t at = 0; at + 2 < mesh.vertices.size(); at += 3) {
        const std::span<const Vertex, 3> corners(&mesh.vertices[at], 3);
        if (keep(corners)) {
            kept.insert(kept.end(), corners.begin(), corners.end());
        }
    }
    mesh.vertices = std::move(kept);
}

void dropEmpty(Model& model) {
    std::erase_if(model.meshes, [](const Mesh& mesh) { return mesh.vertices.empty(); });
}

using Edge = std::pair<std::array<float, 3>, std::array<float, 3>>;

Edge makeEdge(const Vertex& from, const Vertex& to) {
    const Vec3& a = from.position;
    const Vec3& b = to.position;
    return {{a.x, a.y, a.z}, {b.x, b.y, b.z}};
}

Vertex lowered(const Vertex& vertex, float depth, float unitsPerRepeat) {
    Vertex out = vertex;
    out.position.y -= depth;
    for (Vec2& uv : out.uvs) {
        uv.v += depth / unitsPerRepeat;
    }
    return out;
}

float textureScale(const Vertex& a, const Vertex& b) {
    const float repeats = std::hypot(b.uvs[0].u - a.uvs[0].u, b.uvs[0].v - a.uvs[0].v);
    return repeats > 0 ? length(b.position - a.position) / repeats : 0;
}

float textureScale(const Model& model) {
    for (const Mesh& mesh : model.meshes) {
        for (std::size_t at = 0; at + 2 < mesh.vertices.size(); at += 3) {
            const float scale = textureScale(mesh.vertices[at], mesh.vertices[at + 1]);
            if (scale != 0) {
                return scale;
            }
        }
    }
    return 0;
}

std::size_t nextCorner(std::size_t at) { return at % 3 == 2 ? at - 2 : at + 1; }

std::set<Edge> collectEdges(const Model& model) {
    std::set<Edge> out;
    for (const Mesh& mesh : model.meshes) {
        for (std::size_t at = 0; at < mesh.vertices.size(); ++at) {
            out.insert(makeEdge(mesh.vertices[at], mesh.vertices[nextCorner(at)]));
        }
    }
    return out;
}

}  // namespace

void tileTexture(Model& model, const Vec2& times) {
    Vec2 most;
    for (const Mesh& mesh : model.meshes) {
        for (const Vertex& vertex : mesh.vertices) {
            most = {std::max(most.u, vertex.uvs[0].u), std::max(most.v, vertex.uvs[0].v)};
        }
    }
    for (Mesh& mesh : model.meshes) {
        for (Vertex& vertex : mesh.vertices) {
            for (Vec2& uv : vertex.uvs) {
                uv = {uv.u / most.u * times.u, uv.v / most.v * times.v};
            }
        }
    }
}

void paint(Model& model, const Painter& painter) {
    for (Mesh& mesh : model.meshes) {
        mesh.hasColors[0] = true;
        for (Vertex& vertex : mesh.vertices) {
            vertex.colors[0] = painter(vertex);
        }
    }
}

Model withLook(const Model& model, const Look& look) {
    const float oldScale = textureScale(model);
    Model out = model;
    out.textures = look.textures;
    out.materials = {look.material};
    for (Mesh& mesh : out.meshes) {
        mesh.material = 0;
        for (Vertex& vertex : mesh.vertices) {
            for (Vec2& uv : vertex.uvs) {
                uv = {uv.u * oldScale / look.unitsPerRepeat, uv.v * oldScale / look.unitsPerRepeat};
            }
        }
    }
    return out;
}

Model dropTransparent(const Model& model) {
    Model out = model;
    for (Mesh& mesh : out.meshes) {
        keepTriangles(mesh, [](std::span<const Vertex, 3> corners) {
            return std::ranges::any_of(
                corners, [](const Vertex& vertex) { return vertex.colors[0][3] != 0; });
        });
    }
    dropEmpty(out);
    return out;
}

Model filtered(const Model& model, const TriangleFilter& filter) {
    Model out = model;
    for (Mesh& mesh : out.meshes) {
        keepTriangles(mesh, [&](std::span<const Vertex, 3> corners) {
            return filter({corners[0].position, corners[1].position, corners[2].position});
        });
    }
    dropEmpty(out);
    return out;
}

Model doubleSided(const Model& model) {
    Model out = model;
    for (Mesh& mesh : out.meshes) {
        const std::vector<Vertex> front = mesh.vertices;
        for (std::size_t at = 0; at + 2 < front.size(); at += 3) {
            for (const std::size_t corner : {at, at + 2, at + 1}) {
                mesh.vertices.push_back(front[corner]);
                mesh.vertices.back().normal = front[corner].normal * -1;
            }
        }
    }
    return out;
}

Model withSkirt(const Model& model, float below, float depth) {
    const std::set<Edge> edges = collectEdges(model);
    Model out = model;
    for (Mesh& mesh : out.meshes) {
        const std::vector<Vertex> before = mesh.vertices;
        for (std::size_t at = 0; at < before.size(); ++at) {
            const Vertex& a = before[at];
            const Vertex& b = before[nextCorner(at)];
            if (a.position.y > below || b.position.y > below || edges.contains(makeEdge(b, a))) {
                continue;
            }
            const float scale = std::max(1.0F, textureScale(a, b));
            const Vertex underA = lowered(a, depth, scale);
            const Vertex underB = lowered(b, depth, scale);
            mesh.vertices.insert(mesh.vertices.end(), {b, a, underA, b, underA, underB});
        }
    }
    return out;
}

}  // namespace stagekit::shapes
