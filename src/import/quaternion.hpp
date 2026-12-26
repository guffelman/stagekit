#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "stagekit/utility/math.hpp"

namespace stagekit::importer {

struct Quaternion {
    double x = 0;
    double y = 0;
    double z = 0;
    double w = 1;

    [[nodiscard]] Quaternion inverse() const { return {-x, -y, -z, w}; }
    [[nodiscard]] Quaternion normalized() const {
        const double size = std::sqrt(x * x + y * y + z * z + w * w);
        return size > 0 ? Quaternion{x / size, y / size, z / size, w / size} : Quaternion{};
    }
};

inline Quaternion operator*(const Quaternion& a, const Quaternion& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

inline Vec3 operator*(const Quaternion& q, const Vec3& v) {
    const Quaternion out = q * Quaternion{v.x, v.y, v.z, 0} * q.inverse();
    return {static_cast<float>(out.x), static_cast<float>(out.y), static_cast<float>(out.z)};
}

inline Quaternion rotationBetween(const Vec3& from, const Vec3& to) {
    const Vec3 a = normalized(from);
    const Vec3 b = normalized(to);
    const Vec3 axis = cross(a, b);
    const double along = dot(a, b);
    constexpr double kOpposite = -0.999999;
    if (along < kOpposite) {
        const Vec3 side =
            normalized(cross(a, std::abs(a.x) < 0.9F ? Vec3{1, 0, 0} : Vec3{0, 1, 0}));
        return {side.x, side.y, side.z, 0};
    }
    return Quaternion{axis.x, axis.y, axis.z, 1 + along}.normalized();
}

inline Quaternion toQuaternion(const std::array<std::int16_t, 3>& angle) {
    const auto about = [&](std::size_t axis) {
        const double half = angle[axis] * std::numbers::pi / 65536;
        std::array<double, 3> parts{};
        parts[axis] = std::sin(half);
        return Quaternion{parts[0], parts[1], parts[2], std::cos(half)};
    };
    return about(2) * about(1) * about(0);
}

inline Quaternion toQuaternion(const Vec3& x, const Vec3& y, const Vec3& z) {
    const double trace = x.x + y.y + z.z;
    if (trace > 0) {
        return Quaternion{y.z - z.y, z.x - x.z, x.y - y.x, 1 + trace}.normalized();
    }
    if (x.x >= y.y && x.x >= z.z) {
        return Quaternion{1.0 + x.x - y.y - z.z, y.x + x.y, z.x + x.z, y.z - z.y}.normalized();
    }
    if (y.y >= z.z) {
        return Quaternion{y.x + x.y, 1.0 + y.y - x.x - z.z, z.y + y.z, z.x - x.z}.normalized();
    }
    return Quaternion{z.x + x.z, z.y + y.z, 1.0 + z.z - x.x - y.y, x.y - y.x}.normalized();
}

}  // namespace stagekit::importer
