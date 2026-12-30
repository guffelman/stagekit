#include "math.hpp"

namespace body {
namespace {

constexpr float kSmall = 1e-6F;

float safe(float value) { return value > kSmall ? value : kSmall; }

}  // namespace

Vec3 scaleOf(const Matrix& a) {
    return {safe(length(column(a, 0))), safe(length(column(a, 1))), safe(length(column(a, 2)))};
}

Vec3 toLocal(const Matrix& a, Vec3 point) {
    const Vec3 offset = point - position(a);
    const Vec3 x = column(a, 0);
    const Vec3 y = column(a, 1);
    const Vec3 z = column(a, 2);
    return {dot(x, offset) / safe(dot(x, x)), dot(y, offset) / safe(dot(y, y)),
            dot(z, offset) / safe(dot(z, z))};
}

Quat rotationOf(const Matrix& a, Vec3 scale) {
    const Vec3 x = column(a, 0) * (1 / scale.x);
    const Vec3 y = column(a, 1) * (1 / scale.y);
    const Vec3 z = column(a, 2) * (1 / scale.z);
    const float trace = x.x + y.y + z.z;
    if (trace > 0) {
        const float s = __builtin_sqrtf(trace + 1) * 2;
        return normalize({(y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, s / 4});
    }
    if (x.x > y.y && x.x > z.z) {
        const float s = __builtin_sqrtf(safe(1 + x.x - y.y - z.z)) * 2;
        return normalize({s / 4, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s});
    }
    if (y.y > z.z) {
        const float s = __builtin_sqrtf(safe(1 + y.y - x.x - z.z)) * 2;
        return normalize({(y.x + x.y) / s, s / 4, (z.y + y.z) / s, (z.x - x.z) / s});
    }
    const float s = __builtin_sqrtf(safe(1 + z.z - x.x - y.y)) * 2;
    return normalize({(z.x + x.z) / s, (z.y + y.z) / s, s / 4, (x.y - y.x) / s});
}

Matrix compose(Quat q, Vec3 scale, Vec3 at) {
    const float xx = q.x * q.x;
    const float yy = q.y * q.y;
    const float zz = q.z * q.z;
    const Vec3 x =
        Vec3{1 - 2 * (yy + zz), 2 * (q.x * q.y + q.w * q.z), 2 * (q.x * q.z - q.w * q.y)} * scale.x;
    const Vec3 y =
        Vec3{2 * (q.x * q.y - q.w * q.z), 1 - 2 * (xx + zz), 2 * (q.y * q.z + q.w * q.x)} * scale.y;
    const Vec3 z =
        Vec3{2 * (q.x * q.z + q.w * q.y), 2 * (q.y * q.z - q.w * q.x), 1 - 2 * (xx + yy)} * scale.z;
    return {{{x.x, y.x, z.x, at.x}, {x.y, y.y, z.y, at.y}, {x.z, y.z, z.z, at.z}}};
}

}  // namespace body
