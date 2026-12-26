#include "stagekit/level/land.hpp"

#include <algorithm>
#include <cmath>

#include "stagekit/level/scene.hpp"

namespace stagekit::level {
namespace {

int nearestIndex(float along) {
    const float index = std::round((along + Land::kHalfSize) / Land::kSpacing);
    return static_cast<int>(std::clamp(index, 0.0F, static_cast<float>(Land::kCells)));
}

}  // namespace

void addPaint(PaintShares& shares, Paint paint, float amount) {
    for (float& share : shares) {
        share *= 1 - amount;
    }
    shares[static_cast<std::size_t>(paint)] += amount;
}

const LandPoint& Land::nearest(float x, float z) const {
    return at(nearestIndex(x), nearestIndex(z));
}

Vec3 Land::position(int column, int row) const {
    return {static_cast<float>(column) * kSpacing - kHalfSize, at(column, row).height,
            static_cast<float>(row) * kSpacing - kHalfSize};
}

std::optional<float> Land::height(float x, float z) const {
    const float across = (x + kHalfSize) / kSpacing;
    const float down = (z + kHalfSize) / kSpacing;
    if (across < 0 || down < 0 || across > kCells || down > kCells) {
        return std::nullopt;
    }
    const int column = std::min(static_cast<int>(across), kCells - 1);
    const int row = std::min(static_cast<int>(down), kCells - 1);
    const float u = across - static_cast<float>(column);
    const float v = down - static_cast<float>(row);
    const float start = at(column, row).height;
    const float end = at(column + 1, row + 1).height;
    if (u > v) {
        const float corner = at(column + 1, row).height;
        return start + (corner - start) * u + (end - corner) * v;
    }
    const float corner = at(column, row + 1).height;
    return start + (corner - start) * v + (end - corner) * u;
}

float Land::flatness(int column, int row) const {
    const auto slope = [&](int across, int down) {
        const Vec3 from = position(std::max(column - across, 0), std::max(row - down, 0));
        const Vec3 to = position(std::min(column + across, kCells), std::min(row + down, kCells));
        return (to.y - from.y) / (to.x - from.x + to.z - from.z);
    };
    return 1 / std::hypot(1.0F, slope(1, 0), slope(0, 1));
}

float Land::flatnessNear(float x, float z) const {
    return flatness(nearestIndex(x), nearestIndex(z));
}

Object newLand() {
    Object out;
    out.tag = kModelList;
    out.name = "Land";
    out.land = std::make_shared<const Land>();
    return out;
}

}  // namespace stagekit::level
