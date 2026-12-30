#pragma once

#include <array>
#include <set>
#include <span>
#include <unordered_map>
#include <vector>

#include "formats/model_blocks.hpp"

namespace stagekit::model {

void writeBounds(const Bounds& bounds, Writer& out);

class VertexPool {
public:
    using Words = std::array<std::uint32_t, 4>;
    static constexpr std::size_t kMost = 0x10000;

    struct Value {
        Words words{};
        std::size_t count = 0;
    };

    std::size_t add(const Value& value);
    [[nodiscard]] std::size_t count() const { return known_.size(); }
    [[nodiscard]] ByteView view() const { return data_.view(); }

private:
    struct Hash {
        std::size_t operator()(const Words& words) const;
    };

    std::unordered_map<Words, std::size_t, Hash> known_;
    Writer data_;
};

[[nodiscard]] VertexPool::Value attributeValue(const Vertex& vertex, std::uint16_t matrix,
                                               std::uint32_t id);
[[nodiscard]] std::vector<std::uint32_t> vertexAttributes(const Mesh& mesh);

using MatrixSet = std::set<std::uint16_t>;

struct MatrixGroup {
    std::vector<std::uint16_t> matrices;
    std::vector<std::size_t> corners;

    [[nodiscard]] std::size_t missing(const MatrixSet& wanted) const;
    [[nodiscard]] bool hasRoomFor(const MatrixSet& wanted) const;
    void add(const MatrixSet& wanted, std::span<const std::size_t> triangles);
};

enum class TriangleOrder { Kept, Free };

class ShapeWriter {
public:
    // Skinned shapes keep each vertex in the space of the matrix that moves it.
    explicit ShapeWriter(std::span<const Matrix> matrices);

    void add(const Mesh& mesh, TriangleOrder order);
    [[nodiscard]] Bytes writeShapes() const;
    [[nodiscard]] Bytes writeVertices() const;
    [[nodiscard]] std::size_t positionCount() const { return pools_[attribute::kPosition].count(); }
    [[nodiscard]] std::size_t groupCount() const { return groupCount_; }
    [[nodiscard]] const Bounds& bounds() const { return bounds_; }

private:
    [[nodiscard]] std::uint16_t matrixOf(const Mesh& mesh, std::size_t corner) const;
    [[nodiscard]] MatrixSet matricesOf(const Mesh& mesh, std::size_t first) const;
    [[nodiscard]] std::vector<MatrixGroup> inOrder(const Mesh& mesh) const;
    [[nodiscard]] std::vector<MatrixGroup> bySharedMatrices(const Mesh& mesh) const;
    [[nodiscard]] Vertex placed(const Mesh& mesh, std::size_t corner) const;
    void addGroup(const Mesh& mesh, const MatrixGroup& group,
                  std::span<const std::uint32_t> attributes, TriangleOrder order);
    void addStrips(const Mesh& mesh, const MatrixGroup& group,
                   std::span<const std::uint32_t> attributes);
    void addTriangles(const Mesh& mesh, const MatrixGroup& group,
                      std::span<const std::uint32_t> attributes);
    [[nodiscard]] Bytes listed(const Mesh& mesh, const MatrixGroup& group, std::size_t corner,
                               std::span<const std::uint32_t> attributes);

    std::vector<Matrix> inverses_;
    std::array<VertexPool, attribute::kCount> pools_;
    Bounds bounds_;
    std::size_t shapeCount_ = 0;
    std::size_t groupCount_ = 0;
    Writer records_, ids_, descriptors_, matrices_, matrixGroups_, lists_, draws_;
};

}  // namespace stagekit::model
