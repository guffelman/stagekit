#include "stagekit/formats/collision.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "formats/kcl.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kVectorSize = 12;
constexpr float kParallel = 1e-9F;
constexpr float kSeam = 1e-4F;

Vec3 corner(const Vec3& origin, const Vec3& direction, const Vec3& edge, float height) {
    const float along = dot(direction, edge);
    return std::abs(along) < kParallel ? origin : origin + direction * (height / along);
}

bool isOver(const Triangle& triangle, const Vec3& point) {
    for (std::size_t index = 0; index < 3; ++index) {
        const Vec3& a = triangle.corners[index];
        const Vec3& b = triangle.corners[(index + 1) % 3];
        const float x = b.x - a.x;
        const float z = b.z - a.z;
        if (z * (point.x - a.x) - x * (point.z - a.z) < -kSeam * (x * x + z * z)) {
            return false;
        }
    }
    return true;
}

}  // namespace

Vec3 Triangle::normal() const {
    return normalized(cross(corners[1] - corners[0], corners[2] - corners[0]));
}

float Triangle::area() const {
    return length(cross(corners[1] - corners[0], corners[2] - corners[0])) / 2;
}

Collision Collision::readKcl(ByteView data, ByteView plc) {
    const Reader in(data);
    const std::size_t points = in.at<std::uint32_t>(kcl::kPoints);
    const std::size_t normals = in.at<std::uint32_t>(kcl::kNormals);
    const std::size_t prisms = in.at<std::uint32_t>(kcl::kPrisms);
    const std::size_t octree = in.at<std::uint32_t>(kcl::kOctree);
    Collision out;
    out.surfaces = SurfaceTable::read(plc);
    for (std::size_t at = prisms + kcl::kPrismSize; at + kcl::kPrismSize <= octree;
         at += kcl::kPrismSize) {
        const auto normal = [&](std::size_t field) {
            return in.vec3(normals + in.at<std::uint16_t>(at + field) * kVectorSize);
        };
        const float height = in.at<float>(at);
        const Vec3 origin = in.vec3(points + in.at<std::uint16_t>(at + 4) * kVectorSize);
        const Vec3 face = normal(6);
        const Vec3 edge = normal(12);
        const std::uint16_t surface = in.at<std::uint16_t>(at + 14);
        if (surface >= out.surfaces.rows.size()) {
            fail("collision uses surface {} of {}", surface, out.surfaces.rows.size());
        }
        const Vec3 second = corner(origin, cross(normal(10), face), edge, height);
        const Vec3 third = corner(origin, cross(face, normal(8)), edge, height);
        out.triangles.push_back({{origin, second, third}, surface});
    }
    return out;
}

Collision Collision::readDzb(ByteView dzb) {
    const Reader in(dzb);
    const std::size_t points = in.at<std::uint32_t>(4);
    const std::size_t count = in.at<std::uint32_t>(8);
    const std::size_t faces = in.at<std::uint32_t>(12);
    const std::size_t surfaceCount = in.at<std::uint32_t>(0x28);
    const std::size_t surfaces = in.at<std::uint32_t>(0x2C);
    Collision out;
    for (std::size_t index = 0; index < surfaceCount; ++index) {
        Surface surface;
        for (std::size_t word = 0; word < surface.codes.size(); ++word) {
            surface.codes[word] = in.at<std::uint32_t>(surfaces + index * 16 + word * 4);
        }
        out.surfaces.rows.push_back(surface);
    }
    for (std::size_t index = 0; index < count; ++index) {
        const std::size_t face = faces + index * 10;
        Triangle triangle;
        for (std::size_t vertex = 0; vertex < 3; ++vertex) {
            triangle.corners[vertex] =
                in.vec3(points + in.at<std::uint16_t>(face + vertex * 2) * kVectorSize);
        }
        triangle.surface = in.at<std::uint16_t>(face + 6);
        if (triangle.surface >= surfaceCount) {
            fail("collision uses surface {} of {}", triangle.surface, surfaceCount);
        }
        out.triangles.push_back(triangle);
    }
    return out;
}

std::uint16_t Collision::addSurface(const Surface& surface) {
    const auto found = std::ranges::find(surfaces.rows, surface);
    const auto row = static_cast<std::uint16_t>(found - surfaces.rows.begin());
    if (found == surfaces.rows.end()) {
        surfaces.rows.push_back(surface);
    }
    return row;
}

void Collision::append(const Collision& other, const Matrix& matrix) {
    std::vector<std::uint16_t> rows;
    for (const Surface& row : other.surfaces.rows) {
        rows.push_back(addSurface(row));
    }
    const bool mirrored = matrix.mirrored();
    for (Triangle triangle : other.triangles) {
        for (Vec3& point : triangle.corners) {
            point = matrix.point(point);
        }
        if (mirrored) {
            std::swap(triangle.corners[1], triangle.corners[2]);
        }
        triangle.surface = rows.at(triangle.surface);
        triangles.push_back(triangle);
    }
}

std::optional<GroundHit> Collision::ground(const Vec3& from) const {
    std::optional<GroundHit> best;
    for (const Triangle& triangle : triangles) {
        const Vec3 normal = triangle.normal();
        if (normal.y < kMinFloorNormal || surfaces.rows.at(triangle.surface).water ||
            !isOver(triangle, from)) {
            continue;
        }
        const Vec3 offset = from - triangle.corners[0];
        const float height =
            triangle.corners[0].y - (offset.x * normal.x + offset.z * normal.z) / normal.y;
        if (height < from.y && (!best || height > best->height)) {
            best = GroundHit{height, triangle.surface};
        }
    }
    return best;
}

Collision readCollision(const Archive& room) {
    const Bytes* ground = room.find("room.kcl");
    return ground == nullptr ? Collision{} : Collision::readKcl(*ground, room.get("room.plc"));
}

}  // namespace stagekit
