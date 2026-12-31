#include "courage/level/custom_model.hpp"

#include <algorithm>

#include "courage/level/land_file.hpp"
#include "courage/level/land_model.hpp"
#include "courage/level/piece_file.hpp"
#include "courage/level/room_model.hpp"
#include "courage/stage/flames.hpp"
#include "courage/stage/shapes.hpp"
#include "stagekit/import/gltf_meshes.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::level {
namespace {

constexpr unsigned kWallWithoutClimbing = 2;

Collision solidsOf(stagekit::Scene scene) {
    for (SceneObject& object : scene.objects) {
        object.drawn = false;
    }
    Room room(0);
    scene.addTo(room);
    return room.collision();
}

Collision withSurface(Collision shape, const Surface& surface) {
    shape.surfaces.rows.assign(shape.surfaces.rows.size(), surface);
    return shape;
}

CustomModel assemble(stagekit::Scene scene, Collision solid, std::string key) {
    CustomModel out;
    out.scene = std::move(scene);
    out.solid = std::move(solid);
    out.key = std::move(key);
    for (SceneObject& object : out.scene.objects) {
        out.shape.append(shapes::toCollision(object.model), object.matrix);
        object.solid = false;
    }
    return out;
}

CustomModel solidModel(stagekit::Scene scene, std::string key) {
    Collision solid = solidsOf(scene);
    return assemble(std::move(scene), std::move(solid), std::move(key));
}

ModelTimes timesOf(const std::filesystem::path& file) {
    return {std::filesystem::last_write_time(newestVersion(file)),
            fileTime(importer::textureListFile(file))};
}

CustomModel readModel(const std::filesystem::path& file, const std::string& model) {
    if (file.extension() != kPieceExtension) {
        return solidModel(stagekit::Scene::read(file, Lighting::World), modelKey(model));
    }
    PieceData piece = readPiece(readFile(file));
    CustomModel out =
        assemble(sceneOf(std::move(piece.model)), std::move(piece.collision), modelKey(model));
    if (out.solid.triangles.empty()) {
        out.solid = out.shape;
    }
    return out;
}

}  // namespace

std::vector<Lamp> lampsOf(const CustomModel& model, const Object& object) {
    std::vector<Lamp> out = model.scene.lamps;
    for (Lamp& lamp : out) {
        lamp = moved(lamp, object.placement().matrix());
        lamp.flame *= object.flame.size;
        lamp.flameHeight *= object.flame.height;
    }
    return out;
}

Collision CustomModel::collision(ModelUse use) const {
    switch (use) {
        case ModelUse::Solid: return solid;
        case ModelUse::Shown:
        case ModelUse::Creature: return {};
        case ModelUse::Water: return withSurface(shape, Surface{}.asWater());
        case ModelUse::Barrier:
            return withSurface(shape,
                               Surface{}.withWall(kWallWithoutClimbing).withPass(PassFlag::Camera));
    }
    return {};
}

stagekit::Scene sceneOf(Model model) {
    stagekit::Scene out;
    SceneObject& object = out.objects.emplace_back();
    object.model = std::move(model);
    object.solid = false;
    return out;
}

std::string modelKey(const std::string& model) { return std::string(kModelPrefix) + model; }

std::string modelKey(const Object& object) {
    std::string out = modelKey(object.model);
    if (object.plan) {
        out += "#" + std::to_string(object.plan->number);
    }
    return out;
}

std::shared_ptr<const CustomModel> ModelCache::load(const std::filesystem::path& folder,
                                                    const Object& object) {
    const std::scoped_lock lock(mutex_);
    if (object.plan) {
        return loadRoom(folder, object);
    }
    return object.land ? loadLand(folder, object) : loadFile(folder / object.model, object.model);
}

std::shared_ptr<const Look> ModelCache::paints(const std::filesystem::path& file) {
    const auto changed = timesOf(file);
    if (paints_.file != file || paints_.changed != changed) {
        paints_ = {file, changed, std::make_shared<const Look>(readPaints(file))};
    }
    return paints_.look;
}

std::shared_ptr<const CustomModel> ModelCache::loadRoom(const std::filesystem::path& folder,
                                                        const Object& object) {
    const std::filesystem::path looks = folder / object.model;
    const std::string key = modelKey(object);
    const auto changed = timesOf(looks);
    RoomEntry& entry = rooms_[key];
    if (entry.model == nullptr || entry.changed != changed || entry.looks != looks ||
        entry.scale != object.scale || entry.plan != *object.plan) {
        entry = {changed, looks.string(), object.scale, *object.plan,
                 std::make_shared<const CustomModel>(solidModel(roomScene(looks, object), key))};
    }
    return entry.model;
}

std::shared_ptr<const CustomModel> ModelCache::loadLand(const std::filesystem::path& folder,
                                                        const Object& object) {
    const auto look = paints(folder / kPaintsFile);
    LandEntry& entry = lands_[object.model];
    if (entry.land != object.land || entry.paints != look) {
        entry = {object.land, look,
                 std::make_shared<const CustomModel>(landModel(*object.land, *look, object.model))};
    }
    return entry.model;
}

std::shared_ptr<const CustomModel> ModelCache::load(const std::filesystem::path& file,
                                                    const std::string& model) {
    const std::scoped_lock lock(mutex_);
    return loadFile(file, model);
}

std::shared_ptr<const CustomModel> ModelCache::loadFile(const std::filesystem::path& file,
                                                        const std::string& model) {
    const auto changed = timesOf(file);
    Entry& entry = entries_[{file, model}];
    if (entry.model == nullptr || entry.changed != changed) {
        entry.model = std::make_shared<const CustomModel>(readModel(file, model));
        entry.changed = changed;
    }
    return entry.model;
}

}  // namespace stagekit::level
