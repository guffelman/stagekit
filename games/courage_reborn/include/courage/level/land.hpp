#pragma once

#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include "stagekit/utility/math.hpp"
#include "stagekit/utility/names.hpp"

namespace stagekit::level {

enum class Paint { Grass, Dirt, Rock, Sand, Snow };
inline constexpr std::array<std::string_view, 5> kPaintNames{"Grass", "Dirt", "Rock", "Sand",
                                                             "Snow"};
[[nodiscard]] inline Paint readPaint(std::string_view name) {
    return fromName<Paint>(kPaintNames, "paint", name);
}
[[nodiscard]] constexpr std::string_view nameOf(Paint value) {
    return kPaintNames[static_cast<std::size_t>(value)];
}

struct Object;

using PaintShares = std::array<float, kPaintNames.size()>;

void addPaint(PaintShares& shares, Paint paint, float amount);

struct LandPoint {
    float height = 0;
    PaintShares shares{1};
};

class Land {
public:
    static constexpr int kCells = 48;
    static constexpr int kPoints = kCells + 1;
    static constexpr float kSpacing = 200;
    static constexpr float kHalfSize = kCells * kSpacing / 2;

    Land() : points_(static_cast<std::size_t>(kPoints * kPoints)) {}

    [[nodiscard]] std::vector<LandPoint>& points() { return points_; }
    [[nodiscard]] const std::vector<LandPoint>& points() const { return points_; }
    [[nodiscard]] const LandPoint& at(int column, int row) const {
        return points_[static_cast<std::size_t>(row * kPoints + column)];
    }
    [[nodiscard]] const LandPoint& nearest(float x, float z) const;
    [[nodiscard]] Vec3 position(int column, int row) const;
    [[nodiscard]] std::optional<float> height(float x, float z) const;
    [[nodiscard]] float flatness(int column, int row) const;
    [[nodiscard]] float flatnessNear(float x, float z) const;

private:
    std::vector<LandPoint> points_;
};

[[nodiscard]] Object newLand();

}  // namespace stagekit::level
