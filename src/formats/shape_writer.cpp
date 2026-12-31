#include "formats/shape_writer.hpp"

#include <algorithm>
#include <bit>
#include <iterator>
#include <map>
#include <ranges>
#include <set>
#include <utility>

#include "formats/strips.hpp"

namespace stagekit::model {
namespace {

constexpr unsigned kFirstUvMatrix = 30;

using Cost = std::pair<std::size_t, std::size_t>;

VertexPool::Value toValue(const Vec3& v, std::uint16_t matrix) {
    return {{std::bit_cast<std::uint32_t>(v.x), std::bit_cast<std::uint32_t>(v.y),
             std::bit_cast<std::uint32_t>(v.z), matrix},
            3};
}

bool isMatrixIndex(std::uint32_t id) { return id < attribute::kPosition; }

std::vector<std::uint32_t> usedAttributes(const Mesh& mesh, bool skinned) {
    std::vector<std::uint32_t> ids;
    if (skinned) {
        ids.push_back(attribute::kMatrixIndex);
        for (std::uint32_t set = 0; set < kUvSets; ++set) {
            if (mesh.hasUvMatrices[set]) {
                ids.push_back(attribute::kUvMatrix0 + set);
            }
        }
    }
    std::ranges::copy(vertexAttributes(mesh), std::back_inserter(ids));
    return ids;
}

}  // namespace

VertexPool::Value attributeValue(const Vertex& vertex, std::uint16_t matrix, std::uint32_t id) {
    if (id == attribute::kPosition) {
        return toValue(vertex.position, matrix);
    }
    if (id == attribute::kNormal) {
        return toValue(vertex.normal, matrix);
    }
    if (id < attribute::kUv0) {
        return {{Reader(vertex.colors[id - attribute::kColor0]).at<std::uint32_t>(0)}, 1};
    }
    const Vec2& uv = vertex.uvs[id - attribute::kUv0];
    return {{std::bit_cast<std::uint32_t>(uv.u), std::bit_cast<std::uint32_t>(uv.v)}, 2};
}

std::vector<std::uint32_t> vertexAttributes(const Mesh& mesh) {
    std::vector<std::uint32_t> ids{attribute::kPosition};
    if (mesh.hasNormals) {
        ids.push_back(attribute::kNormal);
    }
    for (std::uint32_t set = 0; set < kColorSets; ++set) {
        if (mesh.hasColors[set]) {
            ids.push_back(attribute::kColor0 + set);
        }
    }
    for (std::uint32_t set = 0; set < kUvSets; ++set) {
        if (mesh.hasUvs[set]) {
            ids.push_back(attribute::kUv0 + set);
        }
    }
    return ids;
}

std::size_t MatrixGroup::missing(const MatrixSet& wanted) const {
    return static_cast<std::size_t>(std::ranges::count_if(wanted, [this](std::uint16_t matrix) {
        return std::ranges::find(matrices, matrix) == matrices.end();
    }));
}

bool MatrixGroup::hasRoomFor(const MatrixSet& wanted) const {
    return matrices.size() + missing(wanted) <= kMatrixSlots;
}

void MatrixGroup::add(const MatrixSet& wanted, std::span<const std::size_t> triangles) {
    for (const std::uint16_t matrix : wanted) {
        if (std::ranges::find(matrices, matrix) == matrices.end()) {
            matrices.push_back(matrix);
        }
    }
    for (const std::size_t first : triangles) {
        corners.insert(corners.end(), {first, first + 1, first + 2});
    }
}

void writeBounds(const Bounds& bounds, Writer& out) {
    out.put<float>(length(bounds.size()) / 2);
    out.put(bounds.low);
    out.put(bounds.high);
}

std::size_t VertexPool::Hash::operator()(const Words& words) const {
    std::uint64_t hash = 0;
    for (const std::uint32_t word : words) {
        hash = (hash ^ word) * 0x9E3779B97F4A7C15U;
        hash ^= hash >> 32U;
    }
    return static_cast<std::size_t>(hash);
}

std::size_t VertexPool::add(const Value& value) {
    const auto [found, added] = known_.try_emplace(value.words, known_.size());
    if (added) {
        if (found->second >= kMost) {
            fail("the model has more than {} distinct vertices", kMost);
        }
        for (std::size_t index = 0; index < value.count; ++index) {
            data_.put<std::uint32_t>(value.words[index]);
        }
    }
    return found->second;
}

ShapeWriter::ShapeWriter(std::span<const Matrix> matrices) {
    std::ranges::transform(matrices, std::back_inserter(inverses_), &Matrix::inverse);
}

std::uint16_t ShapeWriter::matrixOf(const Mesh& mesh, std::size_t corner) const {
    return inverses_.empty() ? std::uint16_t{0} : mesh.matrixIndices.at(corner);
}

MatrixSet ShapeWriter::matricesOf(const Mesh& mesh, std::size_t first) const {
    return {matrixOf(mesh, first), matrixOf(mesh, first + 1), matrixOf(mesh, first + 2)};
}

std::vector<MatrixGroup> ShapeWriter::inOrder(const Mesh& mesh) const {
    std::vector<MatrixGroup> out(1);
    for (std::size_t first = 0; first + 2 < mesh.vertices.size(); first += 3) {
        const MatrixSet matrices = matricesOf(mesh, first);
        if (!out.back().hasRoomFor(matrices)) {
            out.emplace_back();
        }
        out.back().add(matrices, std::array{first});
    }
    return out;
}

std::vector<MatrixGroup> ShapeWriter::bySharedMatrices(const Mesh& mesh) const {
    std::map<MatrixSet, std::vector<std::size_t>> left;
    for (std::size_t first = 0; first + 2 < mesh.vertices.size(); first += 3) {
        left[matricesOf(mesh, first)].push_back(first);
    }
    struct Entry {
        const MatrixSet* matrices;
        const std::vector<std::size_t>* triangles;
        Cost cost;
    };
    std::vector<Entry> entries;
    std::map<std::uint16_t, std::set<std::size_t>> users;
    for (const auto& [matrices, triangles] : left) {
        for (const std::uint16_t matrix : matrices) {
            users[matrix].insert(entries.size());
        }
        entries.push_back({&matrices, &triangles, {}});
    }
    std::vector<MatrixGroup> out(1);
    std::set<std::pair<Cost, std::size_t>> waiting;
    const auto weigh = [&](std::size_t index) {
        Entry& entry = entries[index];
        std::size_t rarest = entries.size();
        for (const std::uint16_t matrix : *entry.matrices) {
            rarest = std::min(rarest, users[matrix].size());
        }
        const Cost cost{out.back().missing(*entry.matrices), rarest};
        if (cost != entry.cost) {
            waiting.erase({entry.cost, index});
            waiting.emplace(entry.cost = cost, index);
        }
    };
    const auto weighUsersOf = [&](const auto& matrices) {
        for (const std::uint16_t matrix : matrices) {
            std::ranges::for_each(users[matrix], weigh);
        }
    };
    weighUsersOf(std::views::keys(users));
    while (!waiting.empty()) {
        const auto best = waiting.begin();
        const std::size_t index = best->second;
        const Entry& entry = entries[index];
        if (!out.back().hasRoomFor(*entry.matrices)) {
            const std::vector<std::uint16_t> full = out.back().matrices;
            out.emplace_back();
            weighUsersOf(full);
            continue;
        }
        out.back().add(*entry.matrices, *entry.triangles);
        waiting.erase(best);
        for (const std::uint16_t matrix : *entry.matrices) {
            users[matrix].erase(index);
        }
        weighUsersOf(*entry.matrices);
    }
    return out;
}

Vertex ShapeWriter::placed(const Mesh& mesh, std::size_t corner) const {
    Vertex out = mesh.vertices[corner];
    if (!inverses_.empty()) {
        const Matrix& inverse = inverses_.at(matrixOf(mesh, corner));
        out.position = inverse.point(out.position);
        out.normal = normalized(inverse.direction(out.normal));
    }
    return out;
}

void ShapeWriter::add(const Mesh& mesh, TriangleOrder order) {
    Bounds bounds;
    for (const Vertex& vertex : mesh.vertices) {
        bounds.add(vertex.position);
    }
    bounds_.merge(bounds);
    std::vector<MatrixGroup> groups =
        order == TriangleOrder::Kept ? inOrder(mesh) : bySharedMatrices(mesh);
    if (groups.front().matrices.empty()) {
        groups.front().matrices.push_back(0);
    }
    const bool skinned = groups.size() > 1 || groups.front().matrices.size() > 1;
    const std::uint8_t single = mesh.matrixType == kSkinnedShape ? 0 : mesh.matrixType;
    records_.put<std::uint8_t>(skinned ? kSkinnedShape : single);
    records_.put<std::uint8_t>(0xFF);
    records_.put<std::uint16_t>(groups.size());
    records_.put<std::uint16_t>(descriptors_.size());
    records_.put<std::uint16_t>(groupCount_);
    records_.put<std::uint16_t>(groupCount_);
    records_.put<std::uint16_t>(0xFFFF);
    writeBounds(bounds, records_);
    ids_.put<std::uint16_t>(shapeCount_++);

    const std::vector<std::uint32_t> attributes = usedAttributes(mesh, skinned);
    for (const std::uint32_t id : attributes) {
        descriptors_.put<std::uint32_t>(id);
        descriptors_.put(isMatrixIndex(id) ? IndexType::Direct : IndexType::Index16);
    }
    descriptors_.put<std::uint32_t>(attribute::kEnd);
    descriptors_.put(IndexType::None);
    for (const MatrixGroup& group : groups) {
        addGroup(mesh, group, attributes, order);
    }
}

void ShapeWriter::addGroup(const Mesh& mesh, const MatrixGroup& group,
                           std::span<const std::uint32_t> attributes, TriangleOrder order) {
    ++groupCount_;
    matrixGroups_.put<std::uint16_t>(group.matrices.front());
    matrixGroups_.put<std::uint16_t>(group.matrices.size());
    matrixGroups_.put<std::uint32_t>(matrices_.size() / 2);
    for (const std::uint16_t matrix : group.matrices) {
        matrices_.put<std::uint16_t>(matrix);
    }
    const std::size_t start = lists_.size();
    addStrips(mesh, group, attributes, order);
    lists_.align(kAlignment);
    draws_.put<std::uint32_t>(lists_.size() - start);
    draws_.put<std::uint32_t>(start);
}

Bytes ShapeWriter::listed(const Mesh& mesh, const MatrixGroup& group, std::size_t corner,
                          std::span<const std::uint32_t> attributes) {
    const Vertex vertex = placed(mesh, corner);
    const std::uint16_t matrix = matrixOf(mesh, corner);
    const auto slot =
        static_cast<unsigned>(std::ranges::find(group.matrices, matrix) - group.matrices.begin());
    Writer out;
    for (const std::uint32_t id : attributes) {
        if (isMatrixIndex(id)) {
            out.put<std::uint8_t>(slot * kMatrixRows +
                                  (id == attribute::kMatrixIndex ? 0 : kFirstUvMatrix));
        } else {
            out.put<std::uint16_t>(pools_[id].add(attributeValue(vertex, matrix, id)));
        }
    }
    return out.take();
}

void ShapeWriter::addStrips(const Mesh& mesh, const MatrixGroup& group,
                            std::span<const std::uint32_t> attributes, TriangleOrder order) {
    std::map<Bytes, std::size_t> known;
    std::vector<const Bytes*> vertices;
    std::vector<std::size_t> triangles;
    for (const std::size_t corner : group.corners) {
        const auto [found, added] =
            known.try_emplace(listed(mesh, group, corner, attributes), known.size());
        if (added) {
            vertices.push_back(&found->first);
        }
        triangles.push_back(found->second);
    }
    for (const std::vector<std::size_t>& strip :
         order == TriangleOrder::Kept ? stripsInOrder(triangles) : stripsOf(triangles)) {
        lists_.put(Primitive::Strip);
        lists_.put<std::uint16_t>(strip.size());
        for (const std::size_t vertex : strip) {
            lists_.putBytes(*vertices[vertex]);
        }
    }
}

Bytes ShapeWriter::writeShapes() const {
    const Writer names;
    const std::array<const Writer*, 8> tables{&records_,  &ids_,   &names,         &descriptors_,
                                              &matrices_, &lists_, &matrixGroups_, &draws_};
    Writer block = beginBlock("SHP1");
    block.put<std::uint16_t>(shapeCount_);
    block.put<std::uint16_t>(0xFFFF);
    std::size_t slot = block.size();
    block.fill(tables.size() * 4);
    for (const Writer* table : tables) {
        block.align(kAlignment);
        if (table->size() != 0) {
            block.patch<std::uint32_t>(slot, block.size());
            block.putBytes(table->view());
        }
        slot += 4;
    }
    return finishBlock(std::move(block));
}

Bytes ShapeWriter::writeVertices() const {
    Writer block = beginBlock("VTX1");
    block.put<std::uint32_t>(0x40);
    block.align(0x40);
    for (std::uint32_t id = 0; id < pools_.size(); ++id) {
        if (pools_[id].count() == 0) {
            continue;
        }
        block.put<std::uint32_t>(id);
        block.put<std::uint32_t>(id == attribute::kNormal ? 0 : 1);
        if (id >= attribute::kColor0 && id < attribute::kUv0) {
            block.put(ColorType::RGBA8);
        } else {
            block.put(NumberType::F32);
        }
        block.put<std::uint32_t>(0x00FFFFFF);
    }
    for (const std::uint32_t word : {attribute::kEnd, 1U, 0U, 0x00FFFFFFU}) {
        block.put<std::uint32_t>(word);
    }
    for (std::uint32_t id = 0; id < pools_.size(); ++id) {
        if (pools_[id].count() == 0) {
            continue;
        }
        block.align(kAlignment);
        block.patch<std::uint32_t>(arrayField(id), block.size());
        block.putBytes(pools_[id].view());
    }
    return finishBlock(std::move(block));
}

}  // namespace stagekit::model
