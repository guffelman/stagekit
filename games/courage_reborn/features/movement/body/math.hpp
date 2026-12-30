#pragma once

namespace body {

struct Vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

struct Quat {
    float x = 0;
    float y = 0;
    float z = 0;
    float w = 0;
};

struct Matrix {
    float m[3][4];
};

constexpr Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
constexpr float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(Vec3 v) { return __builtin_sqrtf(dot(v, v)); }

constexpr Quat operator*(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
constexpr Quat conjugate(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }

constexpr Vec3 rotate(Quat q, Vec3 v) {
    const Vec3 axis = {q.x, q.y, q.z};
    const Vec3 side = cross(axis, v) * 2.0F;
    return v + side * q.w + cross(axis, side);
}

inline Quat normalize(Quat q) {
    const float scale = 1.0F / __builtin_sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x * scale, q.y * scale, q.z * scale, q.w * scale};
}

inline Quat turn(Quat q, Vec3 angle) {
    const Quat step = Quat{angle.x, angle.y, angle.z, 0} * q;
    return normalize(
        {q.x + step.x * 0.5F, q.y + step.y * 0.5F, q.z + step.z * 0.5F, q.w + step.w * 0.5F});
}

constexpr Vec3 between(Quat from, Quat to) {
    const Quat q = to * conjugate(from);
    const float scale = q.w < 0 ? -2.0F : 2.0F;
    return {q.x * scale, q.y * scale, q.z * scale};
}

inline Quat blend(Quat from, Quat to, float amount) {
    const float side =
        from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w < 0 ? -amount : amount;
    const float rest = 1 - amount;
    return normalize({from.x * rest + to.x * side, from.y * rest + to.y * side,
                      from.z * rest + to.z * side, from.w * rest + to.w * side});
}

constexpr Vec3 position(const Matrix& a) { return {a.m[0][3], a.m[1][3], a.m[2][3]}; }
constexpr Vec3 column(const Matrix& a, int c) { return {a.m[0][c], a.m[1][c], a.m[2][c]}; }

constexpr Vec3 transform(const Matrix& a, Vec3 v) {
    return column(a, 0) * v.x + column(a, 1) * v.y + column(a, 2) * v.z + position(a);
}

Vec3 scaleOf(const Matrix& a);
Vec3 toLocal(const Matrix& a, Vec3 point);
Quat rotationOf(const Matrix& a, Vec3 scale);
Matrix compose(Quat rotation, Vec3 scale, Vec3 at);

}  // namespace body
