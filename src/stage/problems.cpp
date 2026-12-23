#include <algorithm>
#include <set>

#include "stagekit/stage/stage.hpp"

namespace stagekit {
namespace {

constexpr float kMaxDrop = 300;
constexpr float kGroundTolerance = 20;

class Checker {
public:
    Checker(const Stage& stage, const GameData* game) : stage_(stage), game_(game) {}

    std::vector<std::string> run() {
        if (game_ != nullptr && game_->hasStage(stage_.name())) {
            add("{} is a stage of the original game, pick another name", stage_.name());
        }
        for (const Room& room : stage_.rooms()) {
            checkRoom(room);
        }
        if (std::ranges::all_of(stage_.rooms(),
                                [](const Room& room) { return room.spawns().empty(); })) {
            add("the stage has no spawn, so nobody can enter it");
        }
        for (unsigned index = 0; index < stage_.exits().size(); ++index) {
            checkExit(index);
        }
        return std::move(problems_);
    }

private:
    template <typename... Args>
    void add(std::format_string<Args...> text, Args&&... args) {
        problems_.push_back(std::format(text, std::forward<Args>(args)...));
    }

    void checkRoom(const Room& room) {
        checkModels(room);
        checkSpawns(room);
        for (const Actor& actor : room.actors()) {
            if (!isActor(actor.name)) {
                add("room {} has actor '{}', which the game does not know", room.id(), actor.name);
            }
        }
        for (const unsigned load : room.loadedRooms()) {
            if (std::ranges::find(stage_.rooms(), load, &Room::id) == stage_.rooms().end()) {
                add("room {} loads room {}, which does not exist", room.id(), load);
            }
        }
        markExits(room);
    }

    void checkModels(const Room& room) {
        if (room.models()[0].model().meshes.empty()) {
            add("room {} has nothing to draw in model slot 0", room.id());
        }
        for (std::size_t slot = 0; slot < room.models().size(); ++slot) {
            const std::size_t shapes = room.models()[slot].model().meshes.size();
            if (shapes > Model::kMaxMeshes) {
                add("room {} model {} has {} shapes, the limit is {}: join objects that share a "
                    "material",
                    room.id(), slot, shapes, Model::kMaxMeshes);
            }
        }
    }

    void checkSpawns(const Room& room) {
        std::set<unsigned> ids;
        for (const Spawn& spawn : room.spawns()) {
            if (spawn.id > 0xFE || !ids.insert(spawn.id).second) {
                add("room {} spawn {} is out of range or used twice", room.id(), spawn.id);
            }
            checkGround(room, spawn);
        }
    }

    void markExits(const Room& room) {
        const std::vector<Surface>& surfaces = room.collision().surfaces.rows;
        for (const Triangle& triangle : room.collision().triangles) {
            const unsigned exit = surfaces.at(triangle.surface).exit();
            if (exit == kNoExit) {
                continue;
            }
            if (exit >= stage_.exits().size()) {
                add("room {} has a surface for exit {}, which does not exist", room.id(), exit);
                return;
            }
            const Vec3 center =
                (triangle.corners[0] + triangle.corners[1] + triangle.corners[2]) * (1.0F / 3);
            const auto hit = room.collision().ground(center + Vec3{0, kGroundTolerance, 0});
            if (hit && surfaces.at(hit->surface).exit() == exit) {
                reachedExits_.insert(exit);
            }
        }
    }

    void checkGround(const Room& room, const Spawn& spawn) {
        const auto floor = room.collision().ground(spawn.position + Vec3{0, kGroundTolerance, 0});
        if (!floor) {
            add("room {} spawn {} has no floor under it", room.id(), spawn.id);
            return;
        }
        const float drop = spawn.position.y - floor->height;
        if (drop > kMaxDrop) {
            add("room {} spawn {} is {:.0f} units above the floor", room.id(), spawn.id, drop);
        }
        if (room.collision().surfaces.rows.at(floor->surface).exit() != kNoExit) {
            add("room {} spawn {} stands on an exit", room.id(), spawn.id);
        }
    }

    void checkExit(unsigned index) {
        const Exit& exit = stage_.exits()[index];
        if (!reachedExits_.contains(index)) {
            add("exit {} to {} has no floor that leads to it", index, exit.stage);
        }
        if (exit.stage != stage_.name()) {
            if (game_ != nullptr && !game_->hasStage(exit.stage)) {
                add("exit {} leads to {}, which is not a stage", index, exit.stage);
            }
            return;
        }
        const auto room = std::ranges::find(stage_.rooms(), exit.room, &Room::id);
        if (room == stage_.rooms().end() ||
            std::ranges::find(room->spawns(), exit.spawn, &Spawn::id) == room->spawns().end()) {
            add("exit {} leads to room {} spawn {}, which does not exist", index, exit.room,
                exit.spawn);
        }
    }

    const Stage& stage_;
    const GameData* game_;
    std::set<unsigned> reachedExits_;
    std::vector<std::string> problems_;
};

}  // namespace

std::vector<std::string> Stage::problems(const GameData* game) const {
    return Checker(*this, game).run();
}

}  // namespace stagekit
