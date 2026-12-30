#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "stagekit/plugin/asset.hpp"
#include "stagekit/plugin/far_lights.hpp"
#include "stagekit/plugin/far_windows.hpp"
#include "stagekit/plugin/weather.hpp"
#include "stagekit/plugin/world_areas.hpp"
#include "stagekit/plugin/world_layers.hpp"
#include "stagekit/plugin/world_markers.hpp"
#include "stagekit/plugin/world_picture.hpp"
#include "stagekit/plugin/world_scatter.hpp"
#include "stagekit/plugin/world_water.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

struct PlaceInfo {
    std::string id;
    std::string title;
    std::size_t objects = 0;
    std::string group;
};

struct WorldRegion {
    std::string id;
    Bounds seenFrom;
    std::string parent;
    std::string condition;
    std::size_t objects = 0;
    std::string area;
};

struct WorldSpot {
    std::string id;
    std::string title;
    std::string group;
    Vec3 position;
    float heading = 0;
    std::string area;
};

struct ModelKind {
    std::string id;
    std::string title;
    std::string icon;
};

struct ModelEntry {
    std::string id;
    std::string title;
    std::string kind;
    std::string area;
    std::vector<std::string> tags;
    Vec3 size;
    bool readable = false;
};

struct PlacedObject {
    std::string id;
    std::string whole;
    std::string model;
    std::string variation;
    std::string region;
    std::string parent;
    Vec3 position;
    std::array<float, 4> turn{0, 0, 0, 1};
    Vec3 scale{1, 1, 1};
    float nearest = 0;
    float farthest = 0;
    std::optional<std::uint16_t> paletteRow;
    std::optional<Tone> ownColor;
    float ownColorStrength = 1;
    std::vector<std::pair<std::string, std::string>> facts;

    bool operator==(const PlacedObject&) const = default;
};

struct PlaceModel {
    std::string id;
    Bounds bounds;
    bool readable = false;
    std::vector<PlaceLamp> lamps;
};

struct Place {
    std::vector<PlacedObject> objects;
    std::vector<PlaceModel> models;
    std::vector<std::string> problems;
};

struct PlaceEdits {
    std::vector<PlacedObject> added;
    std::vector<PlacedObject> changed;
    std::vector<PlacedObject> removed;

    [[nodiscard]] bool empty() const { return added.empty() && changed.empty() && removed.empty(); }
};

enum class PlaceNoteKind : std::uint8_t { StaysBehind, LeavesGap, NotPossible };

struct PlaceNote {
    std::string object;
    PlaceNoteKind kind = PlaceNoteKind::StaysBehind;
    std::string text;
};

struct PlaceEffects {
    PlaceEdits along;
    std::vector<PlaceNote> notes;
};

struct PlaceAxis {
    std::string name;
    Vec3 along;
};

class IWorlds {
public:
    virtual ~IWorlds() = default;

    [[nodiscard]] virtual std::vector<PlaceInfo> places() const = 0;
    [[nodiscard]] virtual Place open(const std::string& id) const = 0;
    [[nodiscard]] virtual std::vector<WorldRegion> regions() const { return {}; }
    [[nodiscard]] virtual Place read(const std::string&) const { return {}; }
    [[nodiscard]] virtual std::vector<WorldSpot> spots() const { return {}; }
    [[nodiscard]] virtual std::vector<AreaLevel> areaLevels() const { return {}; }
    [[nodiscard]] virtual std::vector<WorldArea> areas() const { return {}; }
    [[nodiscard]] virtual std::vector<ModelKind> kinds() const { return {}; }
    [[nodiscard]] virtual std::vector<ModelEntry> catalogue() const { return {}; }
    [[nodiscard]] virtual const IWorldLayers* layers() const { return nullptr; }
    [[nodiscard]] virtual const IWorldMarkers* markers() const { return nullptr; }
    [[nodiscard]] virtual std::vector<ScatterPatch> scattered(const std::string&) const {
        return {};
    }
    [[nodiscard]] virtual FarLights farLights(const std::string&) const { return {}; }
    [[nodiscard]] virtual FarLightRules farLightRules() const { return {}; }
    [[nodiscard]] virtual FarWindows farWindows(const std::string&) const { return {}; }
    [[nodiscard]] virtual FarWindowRules farWindowRules() const { return {}; }
    [[nodiscard]] virtual std::vector<WorldWater> waters() const { return {}; }
    [[nodiscard]] virtual std::optional<WaterColors> waterColors() const { return std::nullopt; }
    [[nodiscard]] virtual std::string looks() const { return {}; }
    [[nodiscard]] virtual std::array<PlaceAxis, 3> axes() const {
        return {{{"X", {1, 0, 0}}, {"Y", {0, 1, 0}}, {"Z", {0, 0, 1}}}};
    }
    [[nodiscard]] virtual std::vector<Weather> weathers() const { return {}; }
    [[nodiscard]] virtual WorldLight worldLight() const { return {}; }
    [[nodiscard]] virtual ModelAsset model(const std::string& id,
                                           const std::string& variation) const = 0;
    [[nodiscard]] virtual ModelAsset shape(const std::string& id,
                                           const std::string& variation) const {
        return model(id, variation);
    }
    [[nodiscard]] virtual WorldPicture picture(const std::string&, const PictureWish&) const {
        return {};
    }
    [[nodiscard]] virtual std::vector<std::string> pictureNames(const std::string&) const {
        return {};
    }
    [[nodiscard]] virtual PlaceEffects effects(const std::string&, const PlaceEdits&) const {
        return {};
    }
    virtual void write(const std::string& id, const PlaceEdits& edits,
                       const std::filesystem::path& folder) const = 0;
};

}  // namespace stagekit
