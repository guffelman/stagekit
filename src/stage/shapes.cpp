#include "stagekit/stage/shapes.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "stagekit/stage/nature.hpp"

namespace stagekit::shapes {
namespace {

constexpr float kPathCell = 100;
constexpr float kPathLift = 4;

Model emptyModel(const Look& look) {
    Model model;
    model.textures = look.textures;
    model.materials.push_back(look.material);
    Mesh mesh;
    mesh.hasNormals = true;
    mesh.hasColors[0] = true;
    mesh.hasUvs[0] = true;
    model.meshes.push_back(std::move(mesh));
    return model;
}

Vertex vertex(const Look& look, const Vec3& position, const Vec3& normal, float u, float v) {
    Vertex out;
    out.position = position;
    out.normal = normal;
    out.colors.fill(look.tint);
    out.uvs.fill({u / look.unitsPerRepeat, v / look.unitsPerRepeat});
    return out;
}

void addQuad(Mesh& mesh, const Vertex& a, const Vertex& b, const Vertex& c, const Vertex& d) {
    mesh.vertices.insert(mesh.vertices.end(), {a, c, b, a, d, c});
}

class Grid {
public:
    Grid(int columns, int rows, const PointAt& at) : columns_(columns), rows_(rows) {
        for (int row = 0; row <= rows; ++row) {
            for (int column = 0; column <= columns; ++column) {
                points_.push_back(at(static_cast<float>(column) / static_cast<float>(columns),
                                     static_cast<float>(row) / static_cast<float>(rows)));
            }
        }
        across_ = distances(columns, rows, [&](int i, int j) { return point(i, j); });
        down_ = distances(rows, columns, [&](int i, int j) { return point(j, i); });
    }

    [[nodiscard]] Vertex at(const Look& look, int column, int row) const {
        const Vec3 along =
            point(std::min(column + 1, columns_), row) - point(std::max(column - 1, 0), row);
        const Vec3 down =
            point(column, std::min(row + 1, rows_)) - point(column, std::max(row - 1, 0));
        return vertex(look, point(column, row), normalized(cross(down, along)),
                      across_[static_cast<std::size_t>(column)],
                      down_[static_cast<std::size_t>(row)]);
    }

private:
    [[nodiscard]] const Vec3& point(int column, int row) const {
        return points_[static_cast<std::size_t>(row * (columns_ + 1) + column)];
    }

    template <typename At>
    static std::vector<float> distances(int steps, int lines, const At& at) {
        std::vector<float> out{0};
        for (int step = 1; step <= steps; ++step) {
            float total = 0;
            for (int line = 0; line <= lines; ++line) {
                total += length(at(step, line) - at(step - 1, line));
            }
            out.push_back(out.back() + total / static_cast<float>(lines + 1));
        }
        return out;
    }

    int columns_;
    int rows_;
    std::vector<Vec3> points_;
    std::vector<float> across_;
    std::vector<float> down_;
};

}  // namespace

Model terrain(const Look& look, const Area& area, float spacing, const HeightAt& height,
              const PointFilter& keep) {
    if (area.maxX <= area.minX || area.maxZ <= area.minZ || spacing <= 0) {
        fail("terrain needs a positive size and spacing");
    }
    const auto cells = [&](float extent) {
        return std::max(1, static_cast<int>(extent / spacing));
    };
    const int columns = cells(area.maxX - area.minX);
    const int rows = cells(area.maxZ - area.minZ);
    const float stepX = (area.maxX - area.minX) / static_cast<float>(columns);
    const float stepZ = (area.maxZ - area.minZ) / static_cast<float>(rows);
    std::vector<Vertex> corners;
    for (int row = 0; row <= rows; ++row) {
        for (int column = 0; column <= columns; ++column) {
            const float x = area.minX + stepX * static_cast<float>(column);
            const float z = area.minZ + stepZ * static_cast<float>(row);
            const Vec3 slope{height(x - spacing, z) - height(x + spacing, z), 2 * spacing,
                             height(x, z - spacing) - height(x, z + spacing)};
            corners.push_back(vertex(look, {x, height(x, z), z}, normalized(slope), x, z));
        }
    }
    const auto corner = [&](int column, int row) -> const Vertex& {
        return corners[static_cast<std::size_t>(row * (columns + 1) + column)];
    };
    Model model = emptyModel(look);
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const float x = area.minX + stepX * (static_cast<float>(column) + 0.5F);
            const float z = area.minZ + stepZ * (static_cast<float>(row) + 0.5F);
            if (keep && !keep(x, z)) {
                continue;
            }
            addQuad(model.meshes[0], corner(column, row), corner(column, row + 1),
                    corner(column + 1, row + 1), corner(column + 1, row));
        }
    }
    return model;
}

Model path(const Look& look, std::span<const Vec3> centers, float width, const HeightAt& height) {
    if (centers.size() < 2 || width <= 0) {
        fail("a path needs at least two points and a positive width");
    }
    const int lanes = std::max(1, static_cast<int>(std::ceil(width / kPathCell)));
    std::vector<std::vector<Vertex>> rows;
    float along = 0;
    for (std::size_t index = 0; index < centers.size(); ++index) {
        const Vec3& here = centers[index];
        const Vec3& before = centers[index == 0 ? 0 : index - 1];
        const Vec3& after = centers[std::min(index + 1, centers.size() - 1)];
        const Vec3 side = normalized(cross({0, 1, 0}, {after.x - before.x, 0, after.z - before.z}));
        along += std::hypot(here.x - before.x, here.z - before.z);
        std::vector<Vertex> row;
        for (int lane = 0; lane <= lanes; ++lane) {
            const float across =
                width * (static_cast<float>(lane) / static_cast<float>(lanes) - 0.5F);
            const float x = here.x + side.x * across;
            const float z = here.z + side.z * across;
            row.push_back(vertex(look, {x, height(x, z) + kPathLift, z}, {0, 1, 0}, across, along));
        }
        rows.push_back(std::move(row));
    }
    Model model = emptyModel(look);
    for (std::size_t row = 0; row + 1 < rows.size(); ++row) {
        for (std::size_t lane = 0; lane + 1 < rows[row].size(); ++lane) {
            addQuad(model.meshes[0], rows[row][lane], rows[row + 1][lane], rows[row + 1][lane + 1],
                    rows[row][lane + 1]);
        }
    }
    return model;
}

Model wall(const Look& look, std::span<const Vec3> path, float height) {
    if (path.size() < 2) {
        fail("a wall needs at least two points");
    }
    Model model = emptyModel(look);
    float along = 0;
    for (std::size_t index = 0; index + 1 < path.size(); ++index) {
        const Vec3& a = path[index];
        const Vec3& b = path[index + 1];
        const Vec3 flat{b.x - a.x, 0, b.z - a.z};
        const Vec3 normal = normalized(cross(flat, {0, 1, 0}));
        const float next = along + length(flat);
        const Vec3 up{0, height, 0};
        addQuad(model.meshes[0], vertex(look, a, normal, along, height),
                vertex(look, b, normal, next, height), vertex(look, b + up, normal, next, 0),
                vertex(look, a + up, normal, along, 0));
        along = next;
    }
    return model;
}

Model box(const Look& look, const Vec3& size) {
    Model model = emptyModel(look);
    const Vec3 half = size * 0.5F;
    const auto face = [&](const Vec3& normal, const Vec3& right, const Vec3& up) {
        const float width = std::abs(dot(right, size));
        const float height = std::abs(dot(up, size));
        const auto corner = [&](float x, float y) {
            const Vec3 local = normal + right * x + up * y;
            const Vec3 position{local.x * half.x, local.y * half.y + half.y, local.z * half.z};
            return vertex(look, position, normal, (x + 1) / 2 * width, (1 - y) / 2 * height);
        };
        addQuad(model.meshes[0], corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1));
    };
    face({0, 0, 1}, {1, 0, 0}, {0, 1, 0});
    face({0, 0, -1}, {-1, 0, 0}, {0, 1, 0});
    face({1, 0, 0}, {0, 0, -1}, {0, 1, 0});
    face({-1, 0, 0}, {0, 0, 1}, {0, 1, 0});
    face({0, 1, 0}, {1, 0, 0}, {0, 0, -1});
    face({0, -1, 0}, {1, 0, 0}, {0, 0, 1});
    return model;
}

Model sheet(const Look& look, int columns, int rows, const PointAt& at) {
    if (columns < 1 || rows < 1) {
        fail("a sheet needs at least one column and one row");
    }
    const Grid grid(columns, rows, at);
    Model model = emptyModel(look);
    Mesh& mesh = model.meshes[0];
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const Vertex a = grid.at(look, column, row);
            const Vertex b = grid.at(look, column, row + 1);
            const Vertex c = grid.at(look, column + 1, row + 1);
            const Vertex d = grid.at(look, column + 1, row);
            if (length(a.position - c.position) > length(b.position - d.position)) {
                mesh.vertices.insert(mesh.vertices.end(), {a, d, b, b, d, c});
            } else {
                addQuad(mesh, a, b, c, d);
            }
        }
    }
    return model;
}

Model boulder(const Look& look, const Vec3& size, std::uint32_t seed) {
    constexpr float kPi = std::numbers::pi_v<float>;
    return sheet(look, 12, 7, [&](float across, float down) {
        const float angle = across < 1 ? 2 * kPi * across : 0;
        const float ring = std::sin(kPi * down);
        const Vec3 direction{ring * std::cos(angle), std::cos(kPi * down), -ring * std::sin(angle)};
        const float bump =
            1 + 0.35F * nature::noise(direction.x * 1.7F + direction.z * 0.9F + 7,
                                      direction.y * 1.7F - direction.z * 1.3F + 7, seed);
        return Vec3{direction.x * size.x, direction.y * size.y, direction.z * size.z} * (bump / 2);
    });
}

Collision toCollision(const Model& model, const Surface& surface) {
    Collision out;
    const std::uint16_t row = out.addSurface(surface);
    for (const Mesh& mesh : model.meshes) {
        for (std::size_t at = 0; at + 2 < mesh.vertices.size(); at += 3) {
            out.triangles.push_back({{mesh.vertices[at].position, mesh.vertices[at + 2].position,
                                      mesh.vertices[at + 1].position},
                                     row});
        }
    }
    return out;
}

}  // namespace stagekit::shapes
