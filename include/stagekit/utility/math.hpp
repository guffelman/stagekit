#pragma once

#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace stagekit {

inline constexpr float kDegreesPerUnit = 360.0F / 65536;
inline constexpr float kUnitsPerMeter = 100;

struct Vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
    bool operator==(const Vec3&) const = default;
};

struct Vec2 {
    float u = 0;
    float v = 0;
    bool operator==(const Vec2&) const = default;
};

constexpr Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr Vec3 operator*(const Vec3& a, float k) { return {a.x * k, a.y * k, a.z * k}; }

constexpr float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

constexpr Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline float length(const Vec3& v) { return std::sqrt(dot(v, v)); }

inline Vec3 normalized(const Vec3& v) {
    const float size = length(v);
    return size > 0 ? v * (1 / size) : v;
}

struct Bounds {
    static constexpr float kInfinity = std::numeric_limits<float>::infinity();

    Vec3 low{kInfinity, kInfinity, kInfinity};
    Vec3 high{-kInfinity, -kInfinity, -kInfinity};

    void add(const Vec3& p) {
        low = {std::fmin(low.x, p.x), std::fmin(low.y, p.y), std::fmin(low.z, p.z)};
        high = {std::fmax(high.x, p.x), std::fmax(high.y, p.y), std::fmax(high.z, p.z)};
    }

    void merge(const Bounds& other) {
        if (!other.empty()) {
            add(other.low);
            add(other.high);
        }
    }

    [[nodiscard]] bool empty() const { return low.x > high.x; }
    [[nodiscard]] Vec3 size() const { return empty() ? Vec3{} : high - low; }
    [[nodiscard]] Vec3 center() const { return empty() ? Vec3{} : (low + high) * 0.5F; }
};

class Matrix {
public:
    constexpr Matrix() = default;
    constexpr explicit Matrix(const std::array<float, 12>& cells) : cells_(cells) {}
    constexpr Matrix(const Vec3& x, const Vec3& y, const Vec3& z, const Vec3& origin)
        : cells_{x.x, y.x, z.x, origin.x, x.y, y.y, z.y, origin.y, x.z, y.z, z.z, origin.z} {}

    [[nodiscard]] constexpr float at(std::size_t row, std::size_t column) const {
        return cells_[row * 4 + column];
    }
    [[nodiscard]] constexpr const std::array<float, 12>& cells() const { return cells_; }
    [[nodiscard]] constexpr Vec3 column(std::size_t index) const {
        return {at(0, index), at(1, index), at(2, index)};
    }

    [[nodiscard]] constexpr Vec3 direction(const Vec3& v) const {
        return {at(0, 0) * v.x + at(0, 1) * v.y + at(0, 2) * v.z,
                at(1, 0) * v.x + at(1, 1) * v.y + at(1, 2) * v.z,
                at(2, 0) * v.x + at(2, 1) * v.y + at(2, 2) * v.z};
    }
    [[nodiscard]] constexpr Vec3 point(const Vec3& v) const { return direction(v) + column(3); }
    [[nodiscard]] constexpr Vec3 normal(const Vec3& v) const {
        const Vec3 x = column(0), y = column(1), z = column(2);
        const Vec3 out = cross(y, z) * v.x + cross(z, x) * v.y + cross(x, y) * v.z;
        return mirrored() ? out * -1.0F : out;
    }
    [[nodiscard]] constexpr Matrix inverse() const {
        const float scale = determinant();
        if (scale == 0) {
            return Matrix();
        }
        const Vec3 x = column(0), y = column(1), z = column(2), origin = column(3);
        const Vec3 a = cross(y, z) * (1 / scale);
        const Vec3 b = cross(z, x) * (1 / scale);
        const Vec3 c = cross(x, y) * (1 / scale);
        return Matrix({a.x, b.x, c.x}, {a.y, b.y, c.y}, {a.z, b.z, c.z},
                      {-dot(a, origin), -dot(b, origin), -dot(c, origin)});
    }
    [[nodiscard]] constexpr float determinant() const {
        return dot(cross(column(0), column(1)), column(2));
    }
    [[nodiscard]] constexpr bool mirrored() const { return determinant() < 0; }

private:
    std::array<float, 12> cells_{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
};

constexpr Matrix operator*(const Matrix& a, const Matrix& b) {
    std::array<float, 12> out{};
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 4; ++column) {
            float& cell = out[row * 4 + column];
            cell = column == 3 ? a.at(row, 3) : 0.0F;
            for (std::size_t k = 0; k < 3; ++k) {
                cell += a.at(row, k) * b.at(k, column);
            }
        }
    }
    return Matrix(out);
}

struct Placement {
    Vec3 position;
    Vec3 degrees;
    Vec3 scale{1, 1, 1};

    [[nodiscard]] Matrix matrix() const {
        const auto radians = [](float value) { return value * std::numbers::pi_v<float> / 180; };
        const float sx = std::sin(radians(degrees.x));
        const float cx = std::cos(radians(degrees.x));
        const float sy = std::sin(radians(degrees.y));
        const float cy = std::cos(radians(degrees.y));
        const float sz = std::sin(radians(degrees.z));
        const float cz = std::cos(radians(degrees.z));
        const Vec3 x = Vec3{cy * cz + sy * sx * sz, cx * sz, cy * sx * sz - sy * cz} * scale.x;
        const Vec3 y = Vec3{sy * sx * cz - cy * sz, cx * cz, sy * sz + cy * sx * cz} * scale.y;
        const Vec3 z = Vec3{sy * cx, -sx, cy * cx} * scale.z;
        return Matrix(x, y, z, position);
    }
};

}  // namespace stagekit
