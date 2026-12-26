#pragma once

#include <array>
#include <optional>
#include <vector>

#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/surface.hpp"
#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

inline constexpr float kMinFloorNormal = 0.014F;

struct Triangle {
    std::array<Vec3, 3> corners;
    std::uint16_t surface = 0;

    [[nodiscard]] Vec3 center() const {
        return (corners[0] + corners[1] + corners[2]) * (1.0F / 3);
    }
    [[nodiscard]] Vec3 normal() const;
    [[nodiscard]] float area() const;
};

struct GroundHit {
    float height;
    std::uint16_t surface;
};

struct Collision {
    static constexpr std::size_t kMaxTriangles = 12286;

    std::vector<Triangle> triangles;
    SurfaceTable surfaces;

    [[nodiscard]] static Collision readKcl(ByteView kcl, ByteView plc);
    [[nodiscard]] static Collision readDzb(ByteView dzb);
    [[nodiscard]] Bytes writeKcl() const;

    std::uint16_t addSurface(const Surface& surface);
    void append(const Collision& other, const Matrix& matrix);
    [[nodiscard]] std::optional<GroundHit> ground(const Vec3& from) const;
};

[[nodiscard]] Collision readCollision(const Archive& room);

}  // namespace stagekit
