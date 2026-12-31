#include "formats/strips.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <utility>

namespace stagekit::model {
namespace {

constexpr std::size_t kCorners = 3;
constexpr std::size_t kMaxStrip = 0xFFFF;

struct Strip {
    std::vector<std::size_t> vertices;
    std::vector<std::size_t> triangles;
};

class StripBuilder {
public:
    explicit StripBuilder(std::span<const std::size_t> corners)
        : corners_(corners), used_(corners.size() / kCorners) {
        for (std::size_t triangle = 0; triangle < used_.size(); ++triangle) {
            for (std::size_t turn = 0; turn < kCorners; ++turn) {
                edges_[{corner(triangle, turn), corner(triangle, turn + 1)}].push_back(
                    {triangle, corner(triangle, turn + 2)});
            }
        }
    }

    std::vector<std::vector<std::size_t>> build() {
        std::vector<std::vector<std::size_t>> out;
        for (std::size_t triangle = 0; triangle < used_.size(); ++triangle) {
            if (!used_[triangle]) {
                out.push_back(longestFrom(triangle));
            }
        }
        return out;
    }

private:
    struct Neighbor {
        std::size_t triangle;
        std::size_t vertex;
    };

    [[nodiscard]] std::size_t corner(std::size_t triangle, std::size_t turn) const {
        return corners_[triangle * kCorners + turn % kCorners];
    }

    std::vector<std::size_t> longestFrom(std::size_t triangle) {
        Strip best;
        for (std::size_t turn = 0; turn < kCorners; ++turn) {
            Strip strip = walk(triangle, turn);
            if (strip.triangles.size() > best.triangles.size()) {
                best = std::move(strip);
            }
        }
        mark(best, true);
        return std::move(best.vertices);
    }

    Strip walk(std::size_t triangle, std::size_t turn) {
        Strip out{{corner(triangle, turn), corner(triangle, turn + 1), corner(triangle, turn + 2)},
                  {triangle}};
        used_[triangle] = true;
        while (out.vertices.size() < kMaxStrip) {
            const auto next = after(out);
            if (!next) {
                break;
            }
            used_[next->triangle] = true;
            out.vertices.push_back(next->vertex);
            out.triangles.push_back(next->triangle);
        }
        mark(out, false);
        return out;
    }

    [[nodiscard]] std::optional<Neighbor> after(const Strip& strip) const {
        std::size_t from = strip.vertices.end()[-2];
        std::size_t to = strip.vertices.back();
        if (strip.triangles.size() % 2 != 0) {
            std::swap(from, to);
        }
        const auto edge = edges_.find({from, to});
        if (edge == edges_.end()) {
            return std::nullopt;
        }
        const auto free = std::ranges::find_if(
            edge->second, [&](const Neighbor& next) { return !used_[next.triangle]; });
        return free == edge->second.end() ? std::nullopt : std::optional(*free);
    }

    void mark(const Strip& strip, bool used) {
        for (const std::size_t triangle : strip.triangles) {
            used_[triangle] = used;
        }
    }

    std::span<const std::size_t> corners_;
    std::vector<bool> used_;
    std::map<std::pair<std::size_t, std::size_t>, std::vector<Neighbor>> edges_;
};

using Triangle = std::span<const std::size_t>;

std::optional<std::size_t> across(Triangle triangle, std::size_t from, std::size_t to) {
    for (std::size_t turn = 0; turn < kCorners; ++turn) {
        if (triangle[turn] == from && triangle[(turn + 1) % kCorners] == to) {
            return triangle[(turn + 2) % kCorners];
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> following(const std::vector<std::size_t>& strip, Triangle next) {
    const std::size_t left = strip.end()[-2];
    const std::size_t right = strip.back();
    const bool isTurned = strip.size() % 2 != 0;
    return isTurned ? across(next, right, left) : across(next, left, right);
}

std::vector<std::size_t> startOf(Triangle triangle, Triangle next) {
    std::vector<std::size_t> out(triangle.begin(), triangle.end());
    for (std::size_t turn = 0; turn < kCorners && !next.empty() && !following(out, next); ++turn) {
        std::ranges::rotate(out, out.begin() + 1);
    }
    return out;
}

}  // namespace

std::vector<std::vector<std::size_t>> stripsOf(std::span<const std::size_t> triangles) {
    return StripBuilder(triangles).build();
}

std::vector<std::vector<std::size_t>> stripsInOrder(std::span<const std::size_t> triangles) {
    std::vector<std::vector<std::size_t>> out;
    for (std::size_t first = 0; first < triangles.size(); first += kCorners) {
        const Triangle triangle = triangles.subspan(first, kCorners);
        if (!out.empty() && out.back().size() < kMaxStrip) {
            if (const auto next = following(out.back(), triangle)) {
                out.back().push_back(*next);
                continue;
            }
        }
        const std::size_t after = first + kCorners;
        out.push_back(startOf(
            triangle, after < triangles.size() ? triangles.subspan(after, kCorners) : Triangle{}));
    }
    return out;
}

}  // namespace stagekit::model
