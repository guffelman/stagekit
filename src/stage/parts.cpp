#include <algorithm>
#include <map>
#include <numeric>
#include <tuple>

#include "stagekit/stage/parts.hpp"
#include "stagekit/stage/sculpt.hpp"

namespace stagekit::shapes {
namespace {

std::size_t findRoot(std::vector<std::size_t>& parents, std::size_t item) {
    while (parents[item] != item) {
        parents[item] = parents[parents[item]];
        item = parents[item];
    }
    return item;
}

std::vector<Part> splitMesh(const std::vector<Vertex>& vertices, std::size_t mesh) {
    std::vector<std::size_t> parents(vertices.size() / 3);
    std::iota(parents.begin(), parents.end(), std::size_t{0});
    std::map<std::tuple<float, float, float>, std::size_t> owners;
    for (std::size_t at = 0; at < parents.size() * 3; ++at) {
        const Vec3& p = vertices[at].position;
        const auto [owner, added] = owners.try_emplace({p.x, p.y, p.z}, at / 3);
        if (!added) {
            parents[findRoot(parents, at / 3)] = findRoot(parents, owner->second);
        }
    }
    std::map<std::size_t, Part> found;
    for (std::size_t triangle = 0; triangle < parents.size(); ++triangle) {
        Part& part = found[findRoot(parents, triangle)];
        part.mesh = mesh;
        part.triangles.push_back(triangle);
        for (std::size_t corner = 0; corner < 3; ++corner) {
            part.bounds.add(vertices[triangle * 3 + corner].position);
        }
    }
    std::vector<Part> out;
    for (auto& [root, part] : found) {
        out.push_back(std::move(part));
    }
    return out;
}

bool isNamed(const std::vector<std::string>& names, const std::string& name) {
    return names.empty() || std::ranges::find(names, name) != names.end();
}

bool matches(const Part& part, const std::string& material, const PartFilter& filter) {
    const Vec3 size = part.bounds.size();
    const Vec3 offset = part.bounds.center() - filter.center;
    return isNamed(filter.materials, material) &&
           std::max({size.x, size.y, size.z}) <= filter.maxSize &&
           std::hypot(offset.x, offset.z) <= filter.radius;
}

void moveToOrigin(Model& model, const Vec3& from) {
    for (Mesh& mesh : model.meshes) {
        for (Vertex& vertex : mesh.vertices) {
            vertex.position = vertex.position - from;
        }
    }
}

}  // namespace

std::vector<Part> parts(const Model& model) {
    std::vector<Part> out;
    for (std::size_t index = 0; index < model.meshes.size(); ++index) {
        std::ranges::move(splitMesh(model.meshes[index].vertices, index), std::back_inserter(out));
    }
    return out;
}

Model take(const Model& model, std::span<const Part> chosen) {
    Model out;
    out.textures = model.textures;
    out.materials = model.materials;
    std::map<std::size_t, std::size_t> meshes;
    for (const Part& part : chosen) {
        const Mesh& source = model.meshes[part.mesh];
        const auto [found, added] = meshes.try_emplace(part.mesh, out.meshes.size());
        if (added) {
            out.meshes.push_back(source);
            out.meshes.back().vertices.clear();
        }
        std::vector<Vertex>& vertices = out.meshes[found->second].vertices;
        for (const std::size_t triangle : part.triangles) {
            const auto first = source.vertices.begin() + static_cast<std::ptrdiff_t>(triangle * 3);
            vertices.insert(vertices.end(), first, first + 3);
        }
    }
    return out;
}

Model extract(const Model& model, const PartFilter& filter) {
    for (const std::string& name : filter.materials) {
        if (std::ranges::find(model.materials, name, &Material::name) == model.materials.end()) {
            fail("the model has no material {}", name);
        }
    }
    std::vector<Part> found = parts(model);
    std::erase_if(found, [&](const Part& part) {
        return !matches(part, model.materials[model.meshes[part.mesh].material].name, filter);
    });
    if (found.empty()) {
        fail("nothing to take within {:.0f} of {:.0f}, {:.0f}", filter.radius, filter.center.x,
             filter.center.z);
    }
    Model out = take(model, found);
    const auto lowest = std::ranges::min(found, {}, [](const Part& p) { return p.bounds.low.y; });
    moveToOrigin(out, {filter.center.x, lowest.bounds.low.y, filter.center.z});
    return out;
}

Model cropped(const Model& model, const Bounds& box, const std::vector<std::string>& materials) {
    Model named = model;
    std::erase_if(named.meshes, [&](const Mesh& mesh) {
        return !isNamed(materials, model.materials.at(mesh.material).name);
    });
    Model out = filtered(named, [&](const Corners& corners) {
        return std::ranges::all_of(corners, [&](const Vec3& p) {
            return p.x >= box.low.x && p.x <= box.high.x && p.y >= box.low.y && p.y <= box.high.y &&
                   p.z >= box.low.z && p.z <= box.high.z;
        });
    });
    if (out.meshes.empty()) {
        fail("there is nothing inside the box to cut out");
    }
    moveToOrigin(out, {box.center().x, box.low.y, box.center().z});
    return out;
}

}  // namespace stagekit::shapes
