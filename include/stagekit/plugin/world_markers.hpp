#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "stagekit/formats/image.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

struct MarkerKind {
    std::string id;
    std::string title;
    std::string group;
    std::string icon;
    std::array<float, 3> color{1, 1, 1};
    bool hasPicture = false;
    bool startsHidden = false;
};

struct WorldMarker {
    std::string id;
    std::string kind;
    std::string title;
    Vec3 position;
    float heading = 0;
    bool hasPicture = false;
    std::vector<std::string> links;
    std::vector<std::pair<std::string, std::string>> facts;
    std::string area;
};

enum class DetailTarget : std::uint8_t { None, Marker, Model, Object, Region, Shape, Script };

struct DetailRow {
    std::string title;
    std::string value;
    DetailTarget target = DetailTarget::None;
    std::string targetId;
    std::string source;
    bool isCertain = true;
};

struct DetailSection {
    std::string id;
    std::string title;
    std::string icon;
    std::vector<DetailRow> rows;
    std::vector<DetailSection> sections;
};

struct ScriptText {
    std::string title;
    std::string language;
    std::string text;
};

class IWorldMarkers {
public:
    virtual ~IWorldMarkers() = default;

    [[nodiscard]] virtual std::vector<MarkerKind> kinds() const = 0;
    [[nodiscard]] virtual std::vector<WorldMarker> markers() const = 0;
    [[nodiscard]] virtual Image picture(const std::string& kindOrMarker) const = 0;
    [[nodiscard]] virtual std::vector<DetailSection> details(const std::string& marker) const = 0;
    [[nodiscard]] virtual ScriptText script(const std::string& id) const = 0;
};

}  // namespace stagekit
