#include "stagekit/stage/room_shape.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>
#include <vector>

#include "stagekit/formats/material_fields.hpp"

namespace stagekit::shapes {
namespace {

constexpr float kCell = 250;
constexpr float kShadeReach = 220;
constexpr float kDarkest = 0.5F;
constexpr Vec3 kUp{0, 1, 0};

constexpr std::array<std::pair<std::string_view, DoorSize>, 6> kDoorSizes{{
    {"kshtr00", {380, 380}},
    {"vshuter", {380, 380}},
    {"L3Bdoor", {380, 380}},
    {"fence", {440, 320}},
    {"Tetd", {290, 295}},
    {"lv7saku", {480, 295}},
}};

struct Rect {
    float left;
    float bottom;
    float right;
    float top;

    [[nodiscard]] bool holds(float x, float y) const {
        return x > left && x < right && y > bottom && y < top;
    }
};

struct Face {
    Vec3 origin;
    Vec3 right;
    Vec3 up;
    Rect area;

    [[nodiscard]] float shade(float x, float y) const {
        const float edge = std::min({x - area.left, area.right - x, y - area.bottom, area.top - y});
        const float open = std::clamp(edge / kShadeReach, 0.0F, 1.0F);
        return kDarkest + (1 - kDarkest) * std::sqrt(open);
    }
};

std::vector<float> cuts(float from, float to, std::set<float> at, RoomDetail detail) {
    at.insert({from, to});
    if (detail == RoomDetail::Plain) {
        return {at.begin(), at.end()};
    }
    at.insert({from + kShadeReach / 4, from + kShadeReach, to - kShadeReach, to - kShadeReach / 4});
    const int cells = std::max(1, static_cast<int>((to - from) / kCell));
    for (int cell = 1; cell < cells; ++cell) {
        at.insert(from + (to - from) * static_cast<float>(cell) / static_cast<float>(cells));
    }
    std::erase_if(at, [&](float cut) { return cut < from || cut > to; });
    return {at.begin(), at.end()};
}

class RoomBuilder {
public:
    RoomBuilder(const RoomLooks& looks, RoomDetail detail)
        : detail_(detail),
          floor_(add(looks.floor)),
          wall_(add(looks.wall)),
          ceiling_(add(looks.ceiling)) {}

    struct Skin {
        std::size_t mesh;
        Color tint;
        float unitsPerRepeat;
    };

    void addFace(const Skin& skin, const Face& face, std::span<const Rect> holes = {}) {
        std::set<float> columns;
        std::set<float> rows;
        for (const Rect& hole : holes) {
            columns.insert({hole.left, hole.right});
            rows.insert({hole.bottom, hole.top});
        }
        const std::vector<float> across = cuts(face.area.left, face.area.right, columns, detail_);
        const std::vector<float> up = cuts(face.area.bottom, face.area.top, rows, detail_);
        for (std::size_t row = 0; row + 1 < up.size(); ++row) {
            for (std::size_t column = 0; column + 1 < across.size(); ++column) {
                const Rect cell{across[column], up[row], across[column + 1], up[row + 1]};
                const float x = (cell.left + cell.right) / 2;
                const float y = (cell.bottom + cell.top) / 2;
                if (std::ranges::none_of(holes,
                                         [&](const Rect& hole) { return hole.holds(x, y); })) {
                    addCell(skin, face, cell);
                }
            }
        }
    }

    [[nodiscard]] const Skin& floor() const { return floor_; }
    [[nodiscard]] const Skin& wall() const { return wall_; }
    [[nodiscard]] const Skin& ceiling() const { return ceiling_; }
    [[nodiscard]] Model take() { return std::move(model_); }

private:
    Skin add(const Look& look) {
        Material material = look.material;
        material.values[field::kCullMode] = {0, 0, 0, field::kCullBack};
        for (auto& slot : material.textures) {
            if (slot) {
                *slot += model_.textures.size();
            }
        }
        model_.textures.insert(model_.textures.end(), look.textures.begin(), look.textures.end());
        Mesh mesh;
        mesh.material = model_.materials.size();
        mesh.hasNormals = true;
        mesh.hasColors[0] = true;
        mesh.hasUvs[0] = true;
        model_.materials.push_back(std::move(material));
        model_.meshes.push_back(std::move(mesh));
        return {model_.meshes.size() - 1, look.tint, look.unitsPerRepeat};
    }

    void addCell(const Skin& skin, const Face& face, const Rect& cell) {
        const auto corner = [&](float x, float y) {
            Vertex out;
            out.position = face.origin + face.right * x + face.up * y;
            out.normal = cross(face.right, face.up);
            Color color = skin.tint;
            for (std::size_t channel = 0; channel < 3; ++channel) {
                color[channel] = static_cast<std::uint8_t>(static_cast<float>(color[channel]) *
                                                           face.shade(x, y));
            }
            out.colors.fill(color);
            out.uvs.fill({x / skin.unitsPerRepeat, -y / skin.unitsPerRepeat});
            return out;
        };
        const Vertex a = corner(cell.left, cell.bottom);
        const Vertex b = corner(cell.right, cell.bottom);
        const Vertex c = corner(cell.right, cell.top);
        const Vertex d = corner(cell.left, cell.top);
        std::vector<Vertex>& vertices = model_.meshes[skin.mesh].vertices;
        vertices.insert(vertices.end(), {a, c, b, a, d, c});
    }

    Model model_;
    RoomDetail detail_;
    Skin floor_;
    Skin wall_;
    Skin ceiling_;
};

void addPassage(RoomBuilder& out, const WallFrame& wall, const Rect& hole) {
    const Vec3 left = wall.outward * wall.distance + wall.right * hole.left;
    const Vec3 right = wall.outward * wall.distance + wall.right * hole.right;
    const Vec3 back = wall.outward * -1.0F;
    const float width = hole.right - hole.left;
    const Rect side{0, hole.bottom, kWallDepth, hole.top};
    const Vec3 far = wall.outward * kWallDepth;
    out.addFace(out.wall(), {left, wall.outward, kUp, side});
    out.addFace(out.wall(), {right + far, back, kUp, side});
    out.addFace(out.floor(),
                {left + kUp * hole.bottom, wall.right, wall.outward, {0, 0, width, kWallDepth}});
    out.addFace(out.wall(),
                {left + far + kUp * hole.top, wall.right, back, {0, 0, width, kWallDepth}});
}

}  // namespace

WallFrame wallFrame(Side side, const Vec3& size) {
    switch (side) {
        case Side::North: return {{0, 0, -1}, {1, 0, 0}, size.z / 2, size.x};
        case Side::East: return {{1, 0, 0}, {0, 0, 1}, size.x / 2, size.z};
        case Side::South: return {{0, 0, 1}, {-1, 0, 0}, size.z / 2, size.x};
        case Side::West: return {{-1, 0, 0}, {0, 0, -1}, size.x / 2, size.z};
    }
    return {};
}

std::optional<DoorSize> doorSize(std::string_view actor) {
    const auto found =
        std::ranges::find(kDoorSizes, actor, &std::pair<std::string_view, DoorSize>::first);
    return found != kDoorSizes.end() ? std::optional(found->second) : std::nullopt;
}

Model room(const RoomLooks& looks, const Vec3& size, std::span<const Doorway> doorways,
           RoomDetail detail) {
    if (size.x <= 0 || size.y <= 0 || size.z <= 0) {
        fail("a room needs a positive size");
    }
    RoomBuilder out(looks, detail);
    const Rect ground{-size.x / 2, -size.z / 2, size.x / 2, size.z / 2};
    out.addFace(out.floor(), {{}, {1, 0, 0}, {0, 0, -1}, ground});
    out.addFace(out.ceiling(), {{0, size.y, 0}, {1, 0, 0}, {0, 0, 1}, ground});
    for (const Side side : kSides) {
        const WallFrame wall = wallFrame(side, size);
        const Rect area{-wall.width / 2, 0, wall.width / 2, size.y};
        std::vector<Rect> holes;
        for (const Doorway& door : doorways) {
            const Rect hole{std::max(door.center - door.width / 2, area.left),
                            std::max(door.floor, 0.0F),
                            std::min(door.center + door.width / 2, area.right),
                            std::min(door.floor + door.height, size.y)};
            if (door.side == side && hole.left < hole.right && hole.bottom < hole.top) {
                holes.push_back(hole);
            }
        }
        out.addFace(out.wall(), {wall.outward * wall.distance, wall.right, kUp, area}, holes);
        for (const Rect& hole : holes) {
            addPassage(out, wall, hole);
        }
    }
    return out.take();
}

}  // namespace stagekit::shapes
