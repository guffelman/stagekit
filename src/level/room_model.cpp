#include "stagekit/level/room_model.hpp"

#include <algorithm>
#include <utility>

#include "stagekit/level/room_plan.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::level {
namespace {

struct Part {
    Look look;
    SurfaceName surface;
};

Part findPart(const stagekit::Scene& scene, std::string_view name) {
    for (const SceneObject& object : scene.objects) {
        const auto& materials = object.model.materials;
        const auto found = std::ranges::find(materials, name, &Material::name);
        if (found != materials.end()) {
            Look look = lookOf(object.model, name);
            look.unitsPerRepeat *= length(object.matrix.column(0));
            return {std::move(look),
                    object.surfaces.at(static_cast<std::size_t>(found - materials.begin()))};
        }
    }
    fail("a room needs a material called {}", name);
}

void shrink(Model& model, const Vec3& scale) {
    for (Mesh& mesh : model.meshes) {
        for (Vertex& vertex : mesh.vertices) {
            vertex.position.x /= scale.x;
            vertex.position.y /= scale.y;
            vertex.position.z /= scale.z;
        }
    }
}

}  // namespace

stagekit::Scene roomScene(const std::filesystem::path& looks, const Object& room) {
    const auto source = stagekit::Scene::read(looks, Lighting::World);
    Part floor = findPart(source, "Floor");
    Part wall = findPart(source, "Wall");
    Part ceiling = findPart(source, "Ceiling");
    const shapes::RoomLooks parts{std::move(floor.look), std::move(wall.look),
                                  std::move(ceiling.look)};
    const auto build = [&](shapes::RoomDetail detail) {
        SceneObject object;
        object.name = room.name;
        object.surfaces = {floor.surface, wall.surface, ceiling.surface};
        object.model = shapes::room(parts, roomSize(room), room.plan->doorways, detail);
        shrink(object.model, room.scale);
        object.drawn = detail == shapes::RoomDetail::Shaded;
        object.solid = !object.drawn;
        return object;
    };
    stagekit::Scene out;
    out.objects = {build(shapes::RoomDetail::Shaded), build(shapes::RoomDetail::Plain)};
    return out;
}

}  // namespace stagekit::level
