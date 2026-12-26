#include "stagekit/import/scene.hpp"

#include "import/gltf_nodes.hpp"
#include "stagekit/import/blender.hpp"
#include "stagekit/import/file_kinds.hpp"
#include "stagekit/stage/shapes.hpp"
#include "stagekit/stage/surface_kinds.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/project_paths.hpp"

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

Surface findSurface(const std::map<std::string, Surface>& surfaces, const SurfaceName& wanted,
                    const std::string& object) {
    const auto& [kinds, steps] = SurfaceKinds::known();
    const auto own = surfaces.find(wanted.name);
    const auto kind = kinds.find(wanted.name);
    if (own == surfaces.end() && kind == kinds.end()) {
        fail("{} uses surface '{}', which is not defined", object, wanted.name);
    }
    const Surface surface = own != surfaces.end() ? own->second : kind->second.surface;
    if (wanted.steps.empty()) {
        return surface;
    }
    const auto step = steps.find(wanted.steps);
    if (step == steps.end()) {
        fail("{} uses steps '{}', which do not exist", object, wanted.steps);
    }
    return surface.withMaterial(step->second);
}

}  // namespace

Scene Scene::read(const std::filesystem::path& path, Lighting lighting) {
    const std::string kind = lowerExtension(path);
    if (kind != ".glb" && kind != ".gltf") {
        if (!isModelFile(path)) {
            fail("{} is not a model stagekit can read. It reads {}", path.string(), modelKinds());
        }
        const TemporaryFolder work;
        if (kind != ".blend") {
            const std::filesystem::path opened = work.path() / "scene.blend";
            convertToBlend(path, opened);
            return read(opened, lighting);
        }
        const std::filesystem::path exported = work.path() / "scene.glb";
        exportBlend(path, exported);
        return readGltf(exported, lighting);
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
            const SurfaceName& name = object.surfaces.at(mesh.material);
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
    for (const Lamp& lamp : lamps) {
        room.addLamp(lamp);
    }
}

}  // namespace stagekit
