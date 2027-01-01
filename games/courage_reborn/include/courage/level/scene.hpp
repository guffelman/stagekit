#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "courage/level/model_use.hpp"
#include "courage/stage/lamp.hpp"
#include "courage/stage/room_shape.hpp"
#include "stagekit/formats/layout.hpp"
#include "stagekit/framework/script_info.hpp"
#include "stagekit/plugin/worlds.hpp"
#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit::level {

class Land;
struct StageLight;

using ObjectId = std::uint32_t;

inline constexpr std::string_view kModelList = "MODL";
inline constexpr std::string_view kLightList = "LIGHT";
inline constexpr std::string_view kLampList = "LAMP";
inline constexpr std::string_view kPropList = "PROP";
inline constexpr std::string_view kExitList = "SCLS";
inline constexpr std::string_view kSpawnList = "PLYR";
inline constexpr std::string_view kActorList = "ACTR";
inline constexpr std::string_view kScaledList = "SCOB";
inline constexpr std::string_view kRoomPointList = "RPPN";
inline constexpr std::string_view kStagePointList = "PPNT";

struct SavedPlace {
    Vec3 position;
    std::array<std::int16_t, 3> angle{};
    Vec3 offset;
    bool operator==(const SavedPlace&) const = default;
};

struct PathSpot {
    std::size_t path = 0;
    std::size_t point = 0;
    std::size_t pointCount = 0;
    bool closed = false;
    bool operator==(const PathSpot&) const = default;
};

struct RoomPlan {
    unsigned number = 0;
    std::vector<shapes::Doorway> doorways;
    bool operator==(const RoomPlan&) const = default;
};

struct LampLook {
    Rgb color{0xFF, 0xC8, 0x82};
    float reach = 600;
    float cone = 0;
    bool operator==(const LampLook&) const = default;
};

struct FlameLook {
    float size = 1;
    float height = 1;
    bool operator==(const FlameLook&) const = default;
};

struct ScriptLink {
    std::string name;
    std::string method;
    ObjectId target = 0;
    bool operator==(const ScriptLink&) const = default;
};

struct Object {
    ObjectId id = 0;
    std::size_t file = 0;
    std::string tag;
    std::optional<std::size_t> slot;
    std::string name;
    std::uint32_t params = 0xFFFFFFFF;
    Vec3 position;
    std::array<std::int16_t, 3> angle{};
    std::uint16_t setId = 0xFFFF;
    Vec3 scale{1, 1, 1};
    std::string model;
    ModelUse use = ModelUse::Solid;
    std::shared_ptr<const Land> land;
    std::optional<RoomPlan> plan;
    std::shared_ptr<const StageLight> light;
    std::optional<LampLook> lamp;
    FlameLook flame;
    std::map<std::string, bool> loops;
    std::string script;
    ScriptValues scriptValues;
    std::vector<ScriptLink> scriptLinks;
    std::optional<ExitRecord> exit;
    std::optional<PathSpot> path;
    std::optional<SavedPlace> saved;
    std::shared_ptr<const PlacedObject> prop;
    bool onlyInGame = false;

    void setScript(const std::string& name);
    [[nodiscard]] bool isSpawn() const { return tag == kSpawnList; }
    [[nodiscard]] bool isModel() const { return tag == kModelList; }
    [[nodiscard]] bool isLight() const { return tag == kLightList; }
    [[nodiscard]] bool isLamp() const { return tag == kLampList; }
    [[nodiscard]] bool isProp() const { return prop != nullptr; }
    [[nodiscard]] bool isExitRow() const { return tag == kExitList; }
    [[nodiscard]] bool isPathPoint() const {
        return tag == kRoomPointList || tag == kStagePointList;
    }
    [[nodiscard]] bool isOwn() const { return isModel() || isLight() || isLamp() || isProp(); }
    [[nodiscard]] bool isActor() const { return !isOwn() && !isExitRow() && !isPathPoint(); }
    [[nodiscard]] bool isCreature() const { return isModel() && use == ModelUse::Creature; }
    [[nodiscard]] bool takesScript() const { return isActor() || isCreature(); }
    [[nodiscard]] bool isFixed() const { return isExitRow() || isLight(); }
    [[nodiscard]] bool isStockProp() const { return isProp() && !prop->id.empty(); }
    [[nodiscard]] Placement placement() const;
    [[nodiscard]] Object asSaved() const;
    bool operator==(const Object&) const = default;
};

inline constexpr std::string_view kLayers = "0123456789abcde";

[[nodiscard]] std::optional<unsigned> layerOf(std::string_view list);

struct LayoutFile {
    std::string archive;
    std::string member;
    std::optional<unsigned> room;
    Bytes original;
};

struct Change {
    std::vector<Object> before;
    std::vector<Object> after;
};

class Scene {
public:
    Scene() = default;
    Scene(std::string stage, std::vector<LayoutFile> files);

    [[nodiscard]] const std::string& stage() const { return stage_; }
    [[nodiscard]] const std::vector<LayoutFile>& files() const& { return files_; }
    const std::vector<LayoutFile>& files() const&& = delete;
    [[nodiscard]] const std::map<ObjectId, Object>& objects() const& { return objects_; }
    const std::map<ObjectId, Object>& objects() const&& = delete;
    [[nodiscard]] const Object* find(ObjectId id) const;
    [[nodiscard]] unsigned firstLayer() const;
    [[nodiscard]] ObjectId nextId() { return ++lastId_; }

    void add(Object object);
    void replace(const std::vector<Object>& before, const std::vector<Object>& after);
    void leaveGame();

private:
    std::string stage_;
    std::vector<LayoutFile> files_;
    std::map<ObjectId, Object> objects_;
    ObjectId lastId_ = 0;
};

}  // namespace stagekit::level
