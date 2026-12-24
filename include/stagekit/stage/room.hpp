#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/game/game_data.hpp"

namespace stagekit {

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
    explicit Room(unsigned id) : Room(id, id) {}
    Room(unsigned id, unsigned home) : id_(id), home_(home) {}

    [[nodiscard]] unsigned id() const { return id_; }
    [[nodiscard]] unsigned home() const { return home_; }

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
    unsigned home_;
    std::array<ModelBatch, kModelSlots> models_;
    std::map<std::string, Bytes> animations_;
    Collision collision_;
    std::vector<Spawn> spawns_;
    std::vector<Actor> actors_;
    std::vector<unsigned> loadedRooms_;
};

}  // namespace stagekit
