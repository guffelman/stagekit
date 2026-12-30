#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "stagekit/plugin/asset.hpp"
#include "stagekit/plugin/weather.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

struct PlaceInfo {
    std::string id;
    std::string title;
    std::size_t objects = 0;
};

struct PlacedObject {
    std::string id;
    std::string whole;
    std::string model;
    Vec3 position;
    std::array<float, 4> turn{0, 0, 0, 1};
    Vec3 scale{1, 1, 1};
    float nearest = 0;
    float farthest = 0;
    std::vector<std::pair<std::string, std::string>> facts;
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

class IWorlds {
public:
    virtual ~IWorlds() = default;

    [[nodiscard]] virtual std::vector<PlaceInfo> places() const = 0;
    [[nodiscard]] virtual Place open(const std::string& id) const = 0;
    [[nodiscard]] virtual std::vector<Weather> weathers() const { return {}; }
    [[nodiscard]] virtual ModelAsset model(const std::string& id) const = 0;
    virtual void write(const std::string& id, const PlaceEdits& edits,
                       const std::filesystem::path& folder) const = 0;
};

}  // namespace stagekit
