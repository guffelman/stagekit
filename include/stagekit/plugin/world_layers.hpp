#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "stagekit/utility/math.hpp"

namespace stagekit {

struct LayerInfo {
    std::string id;
    std::string title;
    std::string icon;
    std::array<float, 3> color{1, 1, 1};
    float farthest = 0;
};

struct LayerShape {
    std::string id;
    std::string title;
    std::vector<Vec3> points;
    bool closed = false;
    float width = 0;
    std::optional<float> heading;
    std::vector<std::string> links;
    std::vector<std::pair<std::string, std::string>> facts;
};

class IWorldLayers {
public:
    virtual ~IWorldLayers() = default;

    [[nodiscard]] virtual std::vector<LayerInfo> layers() const = 0;
    [[nodiscard]] virtual std::vector<LayerShape> read(const std::string& layer,
                                                       const Bounds& box) const = 0;
};

}  // namespace stagekit
