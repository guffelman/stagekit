#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "courage/game/game_data.hpp"
#include "courage/stage/lamp.hpp"
#include "courage/stage/light_probes.hpp"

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

[[nodiscard]] std::string clockFile(std::size_t slot);

class ModelBatch {
public:
    void add(const Model& model, const Matrix& matrix);
    [[nodiscard]] bool fits(const Model& model) const;
    [[nodiscard]] const Model& model() const { return model_; }
    [[nodiscard]] Model& model() { return model_; }

private:
    Mesh& meshFor(const Mesh& like, std::size_t material);

    Model model_;
    std::size_t points_ = 0;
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
    void addLamp(const Lamp& lamp) { lamps_.push_back(lamp); }
    [[nodiscard]] Room withFlames() const;
    [[nodiscard]] std::vector<Room> twins(unsigned firstId) const;
    void setProbes(ProbeGrid probes) { probes_ = std::move(probes); }
    void setLongestEdge(float length) { longestEdge_ = length; }
    void setLoadedRooms(std::vector<unsigned> rooms) { loadedRooms_ = std::move(rooms); }

    [[nodiscard]] std::optional<float> groundHeight(float x, float z, float from = 100000) const;
    [[nodiscard]] const std::vector<ModelBatch>& models() const { return models_; }
    [[nodiscard]] std::vector<ModelBatch>& models() { return models_; }
    [[nodiscard]] const std::map<std::string, Bytes>& animations() const { return animations_; }
    [[nodiscard]] const Collision& collision() const { return collision_; }
    [[nodiscard]] const std::vector<Spawn>& spawns() const { return spawns_; }
    [[nodiscard]] const std::vector<Actor>& actors() const { return actors_; }
    [[nodiscard]] const std::vector<Lamp>& lamps() const { return lamps_; }
    [[nodiscard]] const ProbeGrid& probes() const { return probes_; }
    [[nodiscard]] const std::vector<unsigned>& loadedRooms() const { return loadedRooms_; }

private:
    [[nodiscard]] std::size_t slotFor(const Model& model, unsigned wanted);
    [[nodiscard]] bool canBurn(std::size_t slot, const Model& flames) const;

    unsigned id_;
    unsigned home_;
    float longestEdge_ = 0;
    std::vector<ModelBatch> models_ = std::vector<ModelBatch>(kModelSlots);
    std::map<std::string, Bytes> animations_;
    std::size_t flameSlot_ = 0;
    Collision collision_;
    std::vector<Spawn> spawns_;
    std::vector<Actor> actors_;
    std::vector<Lamp> lamps_;
    ProbeGrid probes_;
    std::vector<unsigned> loadedRooms_;
};

}  // namespace stagekit
