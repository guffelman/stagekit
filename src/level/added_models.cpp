#include "stagekit/level/added_models.hpp"

#include <algorithm>
#include <format>
#include <set>

#include "stagekit/stage/hidden_faces.hpp"
#include "stagekit/stage/twin_room.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::level {
namespace {

Room& twinOf(AddedModels& added, unsigned home, std::set<unsigned>& used) {
    const auto found = added.rooms.find(home);
    if (found != added.rooms.end()) {
        return found->second;
    }
    const unsigned id = *used.rbegin() + 1;
    if (id >= kMaxRooms) {
        fail("this stage has no space for models in another room");
    }
    used.insert(id);
    return added.rooms.emplace(home, Room(id, home)).first->second;
}

}  // namespace

RoomNumbers roomNumbers(const Scene& scene) {
    RoomNumbers out;
    std::ranges::transform(scene.files(), std::back_inserter(out), &LayoutFile::room);
    return out;
}

AddedModels buildAdded(const std::filesystem::path& folder, const std::vector<Object>& objects,
                       const RoomNumbers& rooms, ModelCache& cache) {
    AddedModels out;
    out.times = modelTimes(folder, objects);
    std::set<unsigned> used{0};
    for (const auto& room : rooms) {
        used.insert(room.value_or(0));
    }
    for (const Object& object : objects) {
        try {
            const auto model = cache.load(folder, object);
            if (!object.isCreature()) {
                placeModel(*model, object, twinOf(out, rooms.at(object.file).value_or(0), used));
            }
            out.models[modelKey(object)] = model;
        } catch (const std::exception& error) {
            out.problems.push_back(object.name + ": " + error.what());
        }
    }
    return out;
}

void addRooms(const AddedModels& added, const Scene& scene, std::map<std::string, Bytes>& files) {
    if (!added.problems.empty()) {
        fail("{}", added.problems.front());
    }
    if (added.rooms.empty()) {
        return;
    }
    const auto common =
        std::ranges::find(scene.files(), std::optional<unsigned>(), &LayoutFile::room);
    const Stage stage(scene.stage(), scene.stage());
    std::vector<TwinRoom> twins;
    for (const auto& [home, room] : added.rooms) {
        twins.push_back({room.id(), home});
        files[roomArchive(scene.stage(), room.id()).substr(1)] = stage.roomArchive(room);
    }
    const std::string layout = common->archive.substr(1) + "/" + common->member;
    const auto [file, isNew] = files.try_emplace(layout, common->original);
    file->second = addTwinRooms(file->second, twins);
}

}  // namespace stagekit::level
