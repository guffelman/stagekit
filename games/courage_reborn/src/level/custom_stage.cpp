#include "courage/level/custom_stage.hpp"

#include "courage/level/land_file.hpp"
#include "courage/level/layout_patch.hpp"
#include "courage/level/stage_file.hpp"
#include "courage/level/stage_light.hpp"
#include "courage/stage/baked_light.hpp"
#include "courage/stage/check.hpp"
#include "stagekit/import/gltf_meshes.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::level {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kRoom = "R00_00.arc";
constexpr std::string_view kCommon = "Stg_00.arc";
constexpr std::string_view kLayout = "room.dzr";

Scene readLayouts(const std::string& name, const Archive& common, const Archive& room) {
    const std::string folder = "/res/Stage/" + name + "/";
    std::vector<LayoutFile> files;
    files.push_back(
        {folder + std::string(kCommon), "dzs/stage.dzs", std::nullopt, common.get("stage.dzs")});
    files.push_back({folder + std::string(kRoom), "dzr/room.dzr", 0U, room.get(kLayout)});
    return {name, std::move(files)};
}

void setLight(const fs::path& folder, const StageLight& light, bool baked, SkyCache& skies,
              CustomStage& out) {
    out.sky = skies.load(folder, light.sky);
    out.stage.setEnvironment(
        makeEnvironment(baked ? behindBakedLight(light.day) : light.day, *out.sky));
}

const StageLight* bakedLight(const std::vector<Object>& objects) {
    const auto found = std::ranges::find_if(
        objects, [](const Object& object) { return object.light && object.light->baked; });
    return found != objects.end() ? found->light.get() : nullptr;
}

std::string cameraOf(const std::vector<Object>& objects) {
    const auto found = std::ranges::find_if(objects, &Object::isLight);
    return found != objects.end() ? found->light->camera : std::string(kUsualCamera);
}

void measureWaters(const std::vector<Object>& objects, CustomStage& stage) {
    for (const Object& object : objects) {
        const auto model = stage.models.find(modelKey(object));
        if (!object.isModel() || object.use != ModelUse::Water || model == stage.models.end()) {
            continue;
        }
        Bounds area;
        const Matrix matrix = object.placement().matrix();
        for (const Triangle& triangle : model->second->shape.triangles) {
            for (const Vec3& corner : triangle.corners) {
                area.add(matrix.point(corner));
            }
        }
        stage.waters.push_back({object.position, measureWater(stage.collision(), area)});
    }
}

Bytes withObjects(ByteView built, ByteView patched) {
    Layout out;
    for (const bool isObjects : {false, true}) {
        const Layout source = Layout::read(isObjects ? patched : built);
        for (const Layout::Chunk& chunk : source.chunks()) {
            if ((recordSize(chunk.tag) != 0) == isObjects) {
                out.add(chunk.tag, chunk.count, chunk.data);
            }
        }
    }
    return out.write();
}

std::string stageFolder(const std::string& stage) { return "res/Stage/" + stage + "/"; }

}  // namespace

const Collision& CustomStage::collision() const { return stage.rooms().front().collision(); }

void addNotes(const CustomModel& model, const Object& object, std::set<std::string>& out) {
    if (!object.isCreature()) {
        out.insert(model.scene.notes.begin(), model.scene.notes.end());
    }
}

void placeModel(const CustomModel& model, const Object& object, Room& room) {
    if (object.isCreature()) {
        return;
    }
    const Matrix matrix = object.placement().matrix();
    stagekit::Scene scene = model.scene;
    for (SceneObject& part : scene.objects) {
        part.matrix = matrix * part.matrix;
        part.drawn = part.drawn && object.use != ModelUse::Barrier;
    }
    scene.lamps = lampsOf(model, object);
    scene.addTo(room);
    room.addCollisionAt(model.collision(object.use), matrix);
}

FileTimes modelTimes(const fs::path& folder, const std::vector<Object>& objects) {
    FileTimes out;
    for (const Object& object : objects) {
        if (object.isModel()) {
            const fs::path file =
                folder / (object.land ? kPaintsFile : std::string_view(object.model));
            out[file] = fileTime(file);
            const fs::path list = importer::textureListFile(file);
            out[list] = fileTime(list);
            if (list.parent_path() != folder) {
                out[list.parent_path()] = fileTime(list.parent_path());
            }
        }
    }
    return out;
}

CustomStage buildStage(const fs::path& folder, const std::vector<Object>& objects,
                       StageCache& cache, StageUse use) {
    const std::string name = folder.filename().string();
    CustomStage out{.stage = Stage(name, stageTitle(folder)), .times = modelTimes(folder, objects)};
    out.stage.setSettings(
        {.kind = StageKind::Field, .saveSlot = saveSlot(folder), .camera = cameraOf(objects)});
    Room& room = out.stage.room(0);
    const StageLight* const baked = use == StageUse::Play ? bakedLight(objects) : nullptr;
    if (baked != nullptr) {
        room.setLongestEdge(kBakedEdge);
    }
    for (const Object& object : objects) {
        try {
            if (object.light) {
                setLight(folder, *object.light, baked != nullptr, cache.skies, out);
                continue;
            }
            if (object.lamp) {
                room.addLamp(lampOf(object));
                continue;
            }
            const auto loaded = cache.models.load(folder, object);
            placeModel(*loaded, object, room);
            addNotes(*loaded, object, out.notes);
            out.models[modelKey(object)] = loaded;
        } catch (const std::exception& error) {
            out.problems.push_back(object.name + ": " + error.what());
        }
    }
    if (room.spawns().empty()) {
        room.addSpawn({});
    }
    if (baked != nullptr) {
        bakeLight(room, baked->day, bakeQuality(baked->bakeQuality));
    }
    measureWaters(objects, out);
    return out;
}

Scene makeScene(const CustomStage& custom, const std::vector<Object>& objects) {
    Archive common;
    common.add("dzs", "stage.dzs", custom.stage.stageLayout());
    Archive room;
    room.add("dzr", std::string(kLayout), custom.stage.roomLayout(custom.stage.rooms().front()));
    Scene out = readLayouts(custom.stage.name(), common, room);
    for (const Object& object : objects) {
        out.add(object);
    }
    return out;
}

StageFiles exportFiles(const CustomStage& custom) {
    if (!custom.problems.empty()) {
        fail("{}", custom.problems.front());
    }
    auto files = custom.stage.build();
    (void)checkStage(files);
    StageFiles out;
    for (auto& [name, data] : files) {
        out[stageFolder(custom.stage.name()) + name] = std::move(data);
    }
    return out;
}

void setLayout(StageFiles& files, const Scene& scene) {
    Bytes& room = files.at(stageFolder(scene.stage()) + std::string(kRoom));
    const auto built = Archive::read(room);
    Archive patched(built.root());
    for (const auto& [group, files] : built.folders()) {
        for (const auto& [member, data] : files) {
            patched.add(
                group, member,
                member == kLayout ? withObjects(data, patchLayout(scene, kRoomFile)) : data);
        }
    }
    room = patched.write();
}

}  // namespace stagekit::level
