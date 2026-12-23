#include "stagekit/stage/gaps.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <numbers>
#include <set>

#include "stage/room_raycaster.hpp"

namespace stagekit {
namespace {

constexpr float kCellSize = 60;
constexpr float kStepUp = 75;
constexpr float kSideOffset = 25;
constexpr float kMergeDistance = 350;
constexpr float kOffGridX = 0.37F;
constexpr float kOffGridZ = 0.41F;
constexpr float kOffAxis = 0.13F;
constexpr int kDirections = 16;
constexpr std::array<float, 2> kEyeHeights{55, 120};

using Cell = std::pair<int, int>;

class GapList {
public:
    void add(GapKind kind, const std::string& material, const Vec3& from, const Vec3& position,
             float depth) {
        for (Gap& gap : gaps_) {
            if (gap.kind == kind && gap.material == material &&
                length(gap.position - position) < kMergeDistance) {
                gap.depth = std::max(gap.depth, depth);
                ++gap.count;
                return;
            }
        }
        gaps_.push_back({kind, material, from, position, depth});
    }

    std::vector<Gap> take() {
        std::ranges::sort(gaps_, std::greater{}, &Gap::count);
        return std::move(gaps_);
    }

private:
    std::vector<Gap> gaps_;
};

class GapFinder {
public:
    explicit GapFinder(const Room& room) : room_(room), raycaster_(room) {}

    std::vector<Gap> run() {
        for (const Spawn& spawn : room_.spawns()) {
            const Cell cell{static_cast<int>(std::round(spawn.position.x / kCellSize)),
                            static_cast<int>(std::round(spawn.position.z / kCellSize))};
            if (const auto floor = raycaster_.floorAt(centerOf(cell), spawn.position.y + kStepUp)) {
                enter(cell, floor->height);
            }
        }
        while (!waiting_.empty()) {
            const auto [cell, height] = waiting_.front();
            waiting_.pop_front();
            const Vec3 feet = centerOf(cell) + Vec3{0, height, 0};
            lookAround(feet);
            spread(cell, feet);
        }
        return gaps_.take();
    }

private:
    static Vec3 centerOf(const Cell& cell) {
        return {static_cast<float>(cell.first) * kCellSize + kOffGridX, 0,
                static_cast<float>(cell.second) * kCellSize + kOffGridZ};
    }

    void enter(const Cell& cell, float height) {
        if (seen_.insert(cell).second) {
            waiting_.emplace_back(cell, height);
        }
    }

    void spread(const Cell& cell, const Vec3& feet) {
        for (const auto& [x, z] : {Cell{1, 0}, Cell{-1, 0}, Cell{0, 1}, Cell{0, -1}}) {
            const Cell next{cell.first + x, cell.second + z};
            const Vec3 direction{static_cast<float>(x), 0, static_cast<float>(z)};
            if (seen_.contains(next) || raycaster_.isBlocked(feet, direction, kCellSize)) {
                continue;
            }
            const auto floor = raycaster_.floorAt(centerOf(next), feet.y + kStepUp);
            if (!floor) {
                gaps_.add(GapKind::Drop, "", feet, feet, 0);
            } else if (floor->walkable) {
                enter(next, floor->height);
            }
        }
    }

    void lookAround(const Vec3& feet) {
        for (int index = 0; index < kDirections; ++index) {
            const float angle = 2 * std::numbers::pi_v<float> *
                                (static_cast<float>(index) + kOffAxis) / kDirections;
            const Vec3 ray{std::sin(angle), 0, std::cos(angle)};
            for (const float height : kEyeHeights) {
                checkSight(feet + Vec3{0, height, 0}, ray);
            }
            const Vec3 eye = feet + Vec3{0, kEyeHeights.back(), 0};
            if (const auto hit = raycaster_.backfaceAt(eye, ray)) {
                gaps_.add(GapKind::Backface, raycaster_.materialOf(*hit), eye,
                          eye + ray * hit->distance, 0);
            }
        }
    }

    void checkSight(const Vec3& eye, const Vec3& ray) {
        const RayHits hits = raycaster_.cast(eye, ray);
        if (!hits.hasInvisibleWall() && !hits.lacksCollision()) {
            return;
        }
        const Vec3 side = cross(ray, {0, 1, 0}) * kSideOffset;
        const RayHits left = raycaster_.cast(eye - side, ray);
        const RayHits right = raycaster_.cast(eye + side, ray);
        if (hits.hasInvisibleWall() && left.hasInvisibleWall() && right.hasInvisibleWall()) {
            gaps_.add(GapKind::InvisibleWall, "", eye, eye + ray * hits.wall->distance,
                      RayHits::distanceOf(hits.drawn) - hits.wall->distance);
        }
        if (hits.lacksCollision() && left.lacksCollision() && right.lacksCollision()) {
            gaps_.add(GapKind::NoCollision, raycaster_.materialOf(*hits.opaque), eye,
                      eye + ray * hits.opaque->distance,
                      RayHits::distanceOf(hits.wall) - hits.opaque->distance);
        }
    }

    const Room& room_;
    RoomRaycaster raycaster_;
    std::set<Cell> seen_;
    std::deque<std::pair<Cell, float>> waiting_;
    GapList gaps_;
};

}  // namespace

std::string_view describe(GapKind kind) {
    switch (kind) {
        case GapKind::InvisibleWall: return "invisible wall";
        case GapKind::NoCollision: return "can be walked into";
        case GapKind::Backface: return "can be seen through from behind";
        case GapKind::Drop: return "leads off the map";
    }
    return "";
}

std::vector<Gap> findGaps(const Room& room) { return GapFinder(room).run(); }

}  // namespace stagekit
