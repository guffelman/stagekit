#include "stagekit/import/gltf_shapes.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "formats/gltf.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::importer {
namespace {

std::vector<std::size_t> triangles(std::vector<std::size_t> in, int mode) {
    if (mode == gltf::kTriangles) {
        in.resize(in.size() / 3 * 3);
        return in;
    }
    if (mode != gltf::kTriangleStrip && mode != gltf::kTriangleFan) {
        fail("a mesh is made of points or lines, only faces can be used");
    }
    std::vector<std::size_t> out;
    for (std::size_t at = 0; at + 2 < in.size(); ++at) {
        if (mode == gltf::kTriangleFan) {
            out.insert(out.end(), {in[0], in[at + 1], in[at + 2]});
        } else {
            out.insert(out.end(), {in[at + at % 2], in[at + 1 - at % 2], in[at + 2]});
        }
    }
    return out;
}

}  // namespace

Vec2 UvPlace::moved(const Vec4& uv) const {
    const float sine = std::sin(rotation);
    const float cosine = std::cos(rotation);
    const float u = uv[0] * scale.u;
    const float v = uv[1] * scale.v;
    return {cosine * u + sine * v + offset.u, cosine * v - sine * u + offset.v};
}

UvPlace uvPlaceOf(const Json& reference) {
    UvPlace out;
    int set = reference.value("texCoord", 0);
    const Json extensions = reference.value("extensions", Json::object());
    if (const auto found = extensions.find("KHR_texture_transform"); found != extensions.end()) {
        const auto by = found->value("offset", std::array<float, 2>{0, 0});
        const auto size = found->value("scale", std::array<float, 2>{1, 1});
        out.offset = {by[0], by[1]};
        out.scale = {size[0], size[1]};
        out.rotation = found->value("rotation", 0.0F);
        set = found->value("texCoord", set);
    }
    out.name = std::format("TEXCOORD_{}", set);
    return out;
}

bool shareUvs(const Json& one, const Json& other) {
    return one.value("texCoord", 0) == other.value("texCoord", 0) &&
           one.value("extensions", Json::object()) == other.value("extensions", Json::object());
}

std::vector<float> shapeAmounts(const Json& node, const Json& mesh) {
    return node.value("weights", mesh.value("weights", std::vector<float>{}));
}

void addShapeKeys(const GltfFile& file, std::vector<Vertex>& vertices, const Json& primitive,
                  const std::vector<float>& amounts) {
    const Json& targets = list(primitive, "targets");
    for (std::size_t key = 0; key < std::min(amounts.size(), targets.size()); ++key) {
        if (amounts[key] == 0) {
            continue;
        }
        const auto add = [&](const char* name, Vec3 Vertex::* field) {
            if (!targets[key].contains(name)) {
                return;
            }
            const auto moves = file.vectors(targets[key][name].get<std::size_t>());
            if (moves.size() != vertices.size()) {
                fail("a shape key has another number of points than its mesh");
            }
            for (std::size_t index = 0; index < moves.size(); ++index) {
                vertices[index].*field =
                    vertices[index].*field + toVec3(moves[index]) * amounts[key];
            }
        };
        add("POSITION", &Vertex::position);
        add("NORMAL", &Vertex::normal);
    }
}

std::vector<std::size_t> cornersOf(const GltfFile& file, const Json& primitive, std::size_t count) {
    std::vector<std::size_t> order;
    if (primitive.contains("indices")) {
        order = file.indices(primitive["indices"].get<std::size_t>());
    } else {
        order.resize(count);
        std::iota(order.begin(), order.end(), std::size_t{0});
    }
    order = triangles(std::move(order), primitive.value("mode", gltf::kTriangles));
    for (const std::size_t vertex : order) {
        if (vertex >= count) {
            fail("a mesh uses vertex {} of {}", vertex, count);
        }
    }
    return order;
}

std::vector<Influence> readInfluences(const GltfFile& file, const Json& attributes,
                                      std::size_t count) {
    std::vector<Influence> out(count);
    if (!attributes.contains("JOINTS_0") || !attributes.contains("WEIGHTS_0")) {
        return out;
    }
    const auto joints = file.vectors(attributes["JOINTS_0"].get<std::size_t>());
    const auto amounts = file.vectors(attributes["WEIGHTS_0"].get<std::size_t>());
    if (joints.size() != count || amounts.size() != count) {
        fail("a mesh has lists of different lengths");
    }
    for (std::size_t index = 0; index < count; ++index) {
        const float total = std::reduce(amounts[index].begin(), amounts[index].end());
        if (total <= 0) {
            continue;
        }
        for (std::size_t slot = 0; slot < joints[index].size(); ++slot) {
            out[index].joints[slot] = static_cast<std::uint16_t>(joints[index][slot]);
            out[index].amounts[slot] = amounts[index][slot] / total;
        }
    }
    return out;
}

}  // namespace stagekit::importer
