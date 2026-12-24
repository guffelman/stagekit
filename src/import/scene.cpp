#include "stagekit/import/scene.hpp"

#include "import/gltf_nodes.hpp"
#include "stagekit/import/blender.hpp"
#include "stagekit/stage/shapes.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

Scene readGltf(const std::filesystem::path& path, Lighting lighting) {
    try {
        return importer::readNodes(importer::GltfFile(path), lighting);
    } catch (const nlohmann::json::exception& error) {
        fail("{} is not a usable glTF file: {}", path.string(), error.what());
    } catch (const Error& error) {
        fail("{}: {}", path.filename().string(), error.what());
    }
}

const Surface& findSurface(const std::map<std::string, Surface>& surfaces, const std::string& name,
                           const std::string& object) {
    static const Surface kPlain;
    if (const auto found = surfaces.find(name); found != surfaces.end()) {
        return found->second;
    }
    if (name != "default") {
        fail("{} uses surface '{}', which is not defined", object, name);
    }
    return kPlain;
}

}  // namespace

Scene Scene::read(const std::filesystem::path& path, Lighting lighting) {
    if (path.extension() == ".blend") {
        const TemporaryFolder work;
        const std::filesystem::path exported = work.path() / "scene.glb";
        exportBlend(path, exported);
        return readGltf(exported, lighting);
    }
    if (path.extension() != ".glb" && path.extension() != ".gltf") {
        fail("{} must be a .blend, .glb or .gltf file", path.string());
    }
    return readGltf(path, lighting);
}

std::vector<std::filesystem::path> modelParts(const std::filesystem::path& path) {
    std::vector<std::filesystem::path> out;
    if (path.extension() != ".gltf") {
        return out;
    }
    const auto root = nlohmann::json::parse(readText(path), nullptr, false);
    if (root.is_discarded()) {
        fail("{} is not a usable glTF file", path.string());
    }
    for (const char* name : {"buffers", "images"}) {
        for (const auto& part : importer::list(root, name)) {
            const std::string uri = part.value("uri", "");
            if (!uri.empty() && !uri.starts_with("data:")) {
                out.push_back(importer::partPath(uri));
            }
        }
    }
    return out;
}

void Scene::addTo(Room& room, const std::map<std::string, Surface>& surfaces) const {
    for (const SceneObject& object : objects) {
        if (object.drawn) {
            room.addModelAt(object.model, object.matrix, object.slot);
        }
        if (!object.solid) {
            continue;
        }
        for (const Mesh& mesh : object.model.meshes) {
            Model part;
            part.meshes.push_back(mesh);
            const std::string& name = object.surfaces.at(mesh.material);
            room.addCollisionAt(shapes::toCollision(part, findSurface(surfaces, name, object.name)),
                                object.matrix);
        }
    }
    for (const Spawn& spawn : spawns) {
        room.addSpawn(spawn);
    }
    for (const Actor& actor : actors) {
        room.addActor(actor);
    }
}

}  // namespace stagekit
