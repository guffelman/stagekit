#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <map>
#include <numeric>
#include <tuple>

#include "formats/kcl.hpp"
#include "stagekit/formats/collision.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kMaxLeafPrisms = 16;
constexpr std::uint32_t kMinCellShift = 5;
constexpr std::uint32_t kMinAreaShift = 8;
constexpr std::uint32_t kMaxRootCells = 64;
constexpr float kThickness = 1;
constexpr float kMargin = 1;
constexpr float kMinArea = 0.01F;
constexpr std::uint32_t kLeafFlag = 0x80000000;

using PrismIds = std::vector<std::uint16_t>;

class VectorPool {
public:
    std::size_t add(const Vec3& v) {
        const auto [found, added] = known_.try_emplace({v.x, v.y, v.z}, known_.size());
        if (added) {
            data_.put(v);
        }
        if (found->second > 0xFFFF) {
            fail("the room's collision has too many distinct corners or slopes");
        }
        return found->second;
    }

    [[nodiscard]] ByteView view() const { return data_.view(); }

private:
    std::map<std::tuple<float, float, float>, std::size_t> known_;
    Writer data_;
};

struct PrismBounds {
    Bounds bounds;
    Vec3 normal;
    float offset;
};

struct Cell {
    Vec3 low;
    std::uint32_t shift;
    PrismIds prisms;
};

class CollisionWriter {
public:
    explicit CollisionWriter(const std::vector<Triangle>& triangles) {
        for (const Triangle& triangle : triangles) {
            if (triangle.area() >= kMinArea) {
                addPrism(triangle);
            }
        }
        if (bounds_.empty()) {
            fail("the room has nothing solid");
        }
        if (bounds_.size() > Collision::kMaxTriangles) {
            fail("the room has {} solid triangles, the game allows {}", bounds_.size(),
                 Collision::kMaxTriangles);
        }
    }

    Bytes write() {
        sizeGrid();
        const Bytes tree = writeTree();
        Writer out;
        out.fill(kcl::kHeaderSize);
        const auto add = [&](std::size_t field, ByteView data, std::size_t first) {
            out.align(4);
            out.patch<std::uint32_t>(field, out.size() - first);
            out.putBytes(data);
        };
        add(kcl::kPoints, points_.view(), 0);
        add(kcl::kNormals, normals_.view(), 0);
        add(kcl::kPrisms, prisms_.view(), kcl::kPrismSize);
        add(kcl::kOctree, tree, 0);
        out.patch<float>(kcl::kThickness, kThickness);
        out.patch<float>(kcl::kOrigin, low_.x);
        out.patch<float>(kcl::kOrigin + 4, low_.y);
        out.patch<float>(kcl::kOrigin + 8, low_.z);
        for (std::size_t axis = 0; axis < 3; ++axis) {
            out.patch<std::uint32_t>(kcl::kMasks + axis * 4, ~((1U << widths_[axis]) - 1U));
        }
        out.patch<std::uint32_t>(kcl::kShifts, shift_);
        out.patch<std::uint32_t>(kcl::kShifts + 4, widths_[0] - shift_);
        out.patch<std::uint32_t>(kcl::kShifts + 8, widths_[0] + widths_[1] - 2 * shift_);
        return out.take();
    }

private:
    void addPrism(const Triangle& triangle) {
        const auto& [a, b, c] = triangle.corners;
        const Vec3 face = triangle.normal();
        const Vec3 edge = normalized(cross(c - b, face));
        prisms_.put<float>(dot(b - a, edge));
        prisms_.put<std::uint16_t>(points_.add(a));
        prisms_.put<std::uint16_t>(normals_.add(face));
        prisms_.put<std::uint16_t>(normals_.add(normalized(cross(a - c, face))));
        prisms_.put<std::uint16_t>(normals_.add(normalized(cross(b - a, face))));
        prisms_.put<std::uint16_t>(normals_.add(edge));
        prisms_.put<std::uint16_t>(triangle.surface);
        PrismBounds prism{{}, face, dot(face, a)};
        for (const Vec3& point : triangle.corners) {
            prism.bounds.add(point);
            area_.add(point);
        }
        bounds_.push_back(prism);
    }

    void sizeGrid() {
        low_ = area_.low - Vec3{kMargin, kMargin, kMargin};
        const Vec3 size = area_.high - low_;
        std::size_t axis = 0;
        for (const float extent : {size.x, size.y, size.z}) {
            const auto whole = static_cast<std::uint32_t>(extent + kMargin + 1);
            widths_[axis++] =
                std::max(kMinAreaShift, static_cast<std::uint32_t>(std::bit_width(whole)));
        }
        shift_ = std::ranges::min(widths_);
        const auto cells = [&] {
            std::uint32_t total = 1;
            for (const std::uint32_t width : widths_) {
                total <<= std::max(width, shift_) - shift_;
            }
            return total;
        };
        while (cells() > kMaxRootCells) {
            ++shift_;
        }
        for (std::uint32_t& width : widths_) {
            width = std::max(width, shift_);
        }
    }

    [[nodiscard]] static bool touches(const PrismBounds& prism, const Cell& cell) {
        const auto size = static_cast<float>(1U << cell.shift);
        const Vec3 margin{kMargin, kMargin, kMargin};
        const Vec3 low = cell.low - margin;
        const Vec3 high = cell.low + Vec3{size, size, size} + margin;
        const Bounds& b = prism.bounds;
        if (b.high.x < low.x || b.low.x > high.x || b.high.y < low.y || b.low.y > high.y ||
            b.high.z < low.z || b.low.z > high.z) {
            return false;
        }
        const Vec3 center = (low + high) * 0.5F;
        const float half = (high.x - low.x) / 2;
        const float radius =
            half * (std::abs(prism.normal.x) + std::abs(prism.normal.y) + std::abs(prism.normal.z));
        return std::abs(dot(prism.normal, center) - prism.offset) <= radius;
    }

    [[nodiscard]] Cell makeCell(const Vec3& low, std::uint32_t shift, const PrismIds& from) const {
        Cell cell{low, shift, {}};
        std::ranges::copy_if(from, std::back_inserter(cell.prisms),
                             [&](std::uint16_t id) { return touches(bounds_[id - 1U], cell); });
        return cell;
    }

    struct Node {
        std::size_t offset;
        std::vector<Cell> cells;
    };

    struct Leaf {
        std::size_t entry;
        std::size_t node;
        PrismIds prisms;
    };

    [[nodiscard]] Bytes writeTree() const {
        Writer out;
        writeLeaves(writeNodes(out), out);
        return out.take();
    }

    [[nodiscard]] std::vector<Cell> rootCells() const {
        PrismIds all(bounds_.size());
        std::iota(all.begin(), all.end(), std::uint16_t{1});
        const auto size = static_cast<float>(1U << shift_);
        std::vector<Cell> cells;
        for (std::uint32_t z = 0; z < 1U << (widths_[2] - shift_); ++z) {
            for (std::uint32_t y = 0; y < 1U << (widths_[1] - shift_); ++y) {
                for (std::uint32_t x = 0; x < 1U << (widths_[0] - shift_); ++x) {
                    const Vec3 step{static_cast<float>(x), static_cast<float>(y),
                                    static_cast<float>(z)};
                    cells.push_back(makeCell(low_ + step * size, shift_, all));
                }
            }
        }
        return cells;
    }

    std::vector<Leaf> writeNodes(Writer& out) const {
        std::vector<Node> nodes{{0, rootCells()}};
        out.fill(nodes[0].cells.size() * 4);
        std::vector<Leaf> leaves;
        for (std::size_t index = 0; index < nodes.size(); ++index) {
            const Node node = std::move(nodes[index]);
            for (std::size_t child = 0; child < node.cells.size(); ++child) {
                const Cell& cell = node.cells[child];
                const std::size_t entry = node.offset + child * 4;
                if (cell.prisms.size() <= kMaxLeafPrisms || cell.shift <= kMinCellShift) {
                    leaves.push_back({entry, node.offset, cell.prisms});
                    continue;
                }
                out.patch<std::uint32_t>(entry, out.size() - node.offset);
                nodes.push_back({out.size(), split(cell)});
                out.fill(8 * 4);
            }
        }
        return leaves;
    }

    static void writeLeaves(const std::vector<Leaf>& leaves, Writer& out) {
        std::map<PrismIds, std::size_t> lists;
        for (const Leaf& leaf : leaves) {
            const auto [found, added] = lists.try_emplace(leaf.prisms, out.size());
            if (added) {
                for (const std::uint16_t id : leaf.prisms) {
                    out.put<std::uint16_t>(id);
                }
                out.put<std::uint16_t>(0);
            }
            out.patch<std::uint32_t>(leaf.entry, kLeafFlag | (found->second - 2 - leaf.node));
        }
    }

    [[nodiscard]] std::vector<Cell> split(const Cell& cell) const {
        const std::uint32_t shift = cell.shift - 1;
        const auto size = static_cast<float>(1U << shift);
        std::vector<Cell> children;
        for (std::uint32_t child = 0; child < 8; ++child) {
            const Vec3 step{static_cast<float>(child & 1U), static_cast<float>(child >> 1U & 1U),
                            static_cast<float>(child >> 2U)};
            children.push_back(makeCell(cell.low + step * size, shift, cell.prisms));
        }
        return children;
    }

    VectorPool points_, normals_;
    Writer prisms_;
    std::vector<PrismBounds> bounds_;
    Bounds area_;
    Vec3 low_;
    std::array<std::uint32_t, 3> widths_{};
    std::uint32_t shift_ = 0;
};

}  // namespace

Bytes Collision::writeKcl() const { return CollisionWriter(triangles).write(); }

}  // namespace stagekit
