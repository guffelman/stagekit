#pragma once

#include <array>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/game/game_data.hpp"

namespace stagekit {

enum class StageKind : std::uint32_t { Field, Dungeon, Room, BossRoom, CastleTown, CloudSea };

inline constexpr std::array<unsigned, 8> kFreeSaveSlots{5, 12, 13, 14, 15, 28, 29, 30};

struct StageSettings {
    StageKind kind = StageKind::Room;
    unsigned saveSlot = 28;
    float nearPlane = 1;
    float farPlane = 160000;
};

struct Exit {
    std::string stage;
    unsigned room = 0;
    unsigned spawn = 0;
    unsigned layer = 0xF;
};

struct Spawn {
    unsigned id = 0;
    Vec3 position;
    float yaw = 0;
};

struct Actor {
    std::string name;
    Vec3 position;
    std::uint32_t params = 0xFFFFFFFF;
    Vec3 degrees;
};

class ModelBatch {
public:
    void add(const Model& model, const Matrix& matrix);
    [[nodiscard]] const Model& model() const { return model_; }

private:
    Mesh& meshFor(const Mesh& like, std::size_t material);

    Model model_;
};

class Room {
public:
    explicit Room(unsigned id) : id_(id) {}

    [[nodiscard]] unsigned id() const { return id_; }

    void addModel(const Model& model, const Placement& placement = {}, unsigned slot = 0) {
        addModelAt(model, placement.matrix(), slot);
    }
    void addModelAt(const Model& model, const Matrix& matrix, unsigned slot = 0);
    void addCollision(const Collision& collision, const Placement& placement = {}) {
        addCollisionAt(collision, placement.matrix());
    }
    void addCollision(const Model& model, const Placement& placement = {},
                      const Surface& surface = {});
    void addCollisionAt(const Collision& collision, const Matrix& matrix);
    void place(const Model& model, const Placement& placement = {}, const Surface& surface = {});
    void addAssets(const RoomAssets& assets);
    void addAnimation(const std::string& name, const Bytes& animation);
    void addExitPad(const Vec3& center, float halfX, float halfZ, unsigned exit);
    void addSpawn(const Spawn& spawn) { spawns_.push_back(spawn); }
    void addActor(const Actor& actor) { actors_.push_back(actor); }
    void setLoadedRooms(std::vector<unsigned> rooms) { loadedRooms_ = std::move(rooms); }

    [[nodiscard]] std::optional<float> groundHeight(float x, float z, float from = 100000) const;
    [[nodiscard]] const std::array<ModelBatch, kModelSlots>& models() const { return models_; }
    [[nodiscard]] const std::map<std::string, Bytes>& animations() const { return animations_; }
    [[nodiscard]] const Collision& collision() const { return collision_; }
    [[nodiscard]] const std::vector<Spawn>& spawns() const { return spawns_; }
    [[nodiscard]] const std::vector<Actor>& actors() const { return actors_; }
    [[nodiscard]] const std::vector<unsigned>& loadedRooms() const { return loadedRooms_; }

private:
    unsigned id_;
    std::array<ModelBatch, kModelSlots> models_;
    std::map<std::string, Bytes> animations_;
    Collision collision_;
    std::vector<Spawn> spawns_;
    std::vector<Actor> actors_;
    std::vector<unsigned> loadedRooms_;
};

class Stage {
public:
    Stage(std::string name, std::string title);

    Room& room(unsigned id);
    unsigned addExit(const Exit& exit);
    void setEnvironment(Environment environment) { environment_ = std::move(environment); }
    void setKind(StageKind kind) { settings_.kind = kind; }
    void setSettings(const StageSettings& settings);
    void setFootstep(unsigned material, unsigned variant, unsigned sound);

    [[nodiscard]] const std::string& name() const { return name_; }
    [[nodiscard]] const std::string& title() const { return title_; }
    [[nodiscard]] const std::deque<Room>& rooms() const { return rooms_; }
    [[nodiscard]] const std::vector<Exit>& exits() const { return exits_; }

    [[nodiscard]] std::vector<std::string> problems(const GameData* game = nullptr) const;
    [[nodiscard]] std::map<std::string, Bytes> build() const;

private:
    [[nodiscard]] Bytes stageLayout() const;
    [[nodiscard]] RoomEntry roomEntry(unsigned id) const;
    [[nodiscard]] Bytes roomLayout(const Room& room) const;
    [[nodiscard]] Bytes roomArchive(const Room& room) const;

    std::string name_;
    std::string title_;
    StageSettings settings_;
    Bytes footsteps_ = defaultFootsteps();
    std::deque<Room> rooms_;
    std::vector<Exit> exits_;
    Environment environment_;
};

[[nodiscard]] std::span<const std::string_view> actorNames();
[[nodiscard]] bool isActor(std::string_view name);

}  // namespace stagekit
