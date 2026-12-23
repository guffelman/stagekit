#include <algorithm>
#include <array>
#include <bit>
#include <set>
#include <unordered_map>

#include "formats/model_blocks.hpp"

namespace stagekit {
namespace {

using model::beginBlock;
using model::finishBlock;
using model::HierarchyNode;
namespace attribute = model::attribute;

constexpr std::uint32_t kJointStart = 0x18;
constexpr std::uint32_t kJointSize = 0x40;
constexpr std::size_t kMaxIndex = 0xFFFF;
constexpr std::size_t kMaxListVertices = 65532;

void writeBounds(const Bounds& bounds, Writer& out) {
    out.put<float>(length(bounds.size()) / 2);
    out.put(bounds.low);
    out.put(bounds.high);
}

using Words = std::array<std::uint32_t, 3>;

struct Value {
    Words words{};
    std::size_t count = 0;
};

struct WordsHash {
    std::size_t operator()(const Words& words) const {
        std::uint64_t hash = 0;
        for (const std::uint32_t word : words) {
            hash = (hash ^ word) * 0x9E3779B97F4A7C15U;
            hash ^= hash >> 32U;
        }
        return static_cast<std::size_t>(hash);
    }
};

Value toValue(const Vec3& v) {
    return {{std::bit_cast<std::uint32_t>(v.x), std::bit_cast<std::uint32_t>(v.y),
             std::bit_cast<std::uint32_t>(v.z)},
            3};
}

Value attributeValue(const Vertex& vertex, std::uint32_t id) {
    if (id == attribute::kPosition) {
        return toValue(vertex.position);
    }
    if (id == attribute::kNormal) {
        return toValue(vertex.normal);
    }
    if (id < attribute::kUv0) {
        return {{Reader(vertex.colors[id - attribute::kColor0]).at<std::uint32_t>(0)}, 1};
    }
    const Vec2& uv = vertex.uvs[id - attribute::kUv0];
    return {{std::bit_cast<std::uint32_t>(uv.u), std::bit_cast<std::uint32_t>(uv.v)}, 2};
}

class VertexPool {
public:
    std::size_t add(const Value& value) {
        const auto [found, added] = known_.try_emplace(value.words, known_.size());
        if (added) {
            if (found->second > kMaxIndex) {
                fail("the model has more than {} distinct vertices", kMaxIndex + 1);
            }
            for (std::size_t index = 0; index < value.count; ++index) {
                data_.put<std::uint32_t>(value.words[index]);
            }
        }
        return found->second;
    }

    [[nodiscard]] std::size_t count() const { return known_.size(); }
    [[nodiscard]] ByteView view() const { return data_.view(); }

private:
    std::unordered_map<Words, std::size_t, WordsHash> known_;
    Writer data_;
};

std::vector<std::uint32_t> usedAttributes(const Mesh& mesh) {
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

class ModelWriter {
public:
    explicit ModelWriter(const Model& source) : model_(source) {}

    Bytes write() {
        if (model_.triangleCount() == 0) {
            fail("the model has nothing to draw");
        }
        if (model_.meshes.size() > Model::kMaxMeshes) {
            fail("a model has {} shapes, the limit is {}", model_.meshes.size(), Model::kMaxMeshes);
        }
        for (const Mesh& mesh : model_.meshes) {
            addMaterial(mesh.material);
            addShape(mesh);
        }
        const std::vector<Bytes> blocks{writeInfo(),
                                        writeVertices(),
                                        writeEnvelopes(),
                                        writeDraw(),
                                        writeJoint(),
                                        writeShapes(),
                                        model::writeMaterials(materials_),
                                        model::writeTextures(model_.textures)};
        Writer out;
        out.putText("J3D2bmd3");
        out.put<std::uint32_t>(0);
        out.put<std::uint32_t>(blocks.size());
        out.putText("SVR3");
        out.fill(12, 0xFF);
        for (const Bytes& block : blocks) {
            out.putBytes(block);
        }
        out.patch<std::uint32_t>(8, out.size());
        return out.take();
    }

private:
    void addMaterial(std::size_t index) {
        if (index >= model_.materials.size()) {
            fail("a mesh uses material {} of {}", index, model_.materials.size());
        }
        materials_.push_back(model_.materials[index]);
        if (!used_.insert(index).second) {
            materials_.back().name += std::format("_{}", materials_.size() - 1);
        }
    }

    void addShape(const Mesh& mesh) {
        Bounds bounds;
        for (const Vertex& vertex : mesh.vertices) {
            bounds.add(vertex.position);
            bounds_.add(vertex.position);
        }
        const std::size_t number = materials_.size() - 1;
        records_.put<std::uint8_t>(0);
        records_.put<std::uint8_t>(0xFF);
        records_.put<std::uint16_t>(1);
        records_.put<std::uint16_t>(descriptors_.size());
        records_.put<std::uint16_t>(number);
        records_.put<std::uint16_t>(number);
        records_.put<std::uint16_t>(0xFFFF);
        writeBounds(bounds, records_);
        ids_.put<std::uint16_t>(number);

        const std::vector<std::uint32_t> attributes = usedAttributes(mesh);
        for (const std::uint32_t id : attributes) {
            descriptors_.put<std::uint32_t>(id);
            descriptors_.put(model::IndexType::Index16);
        }
        descriptors_.put<std::uint32_t>(attribute::kEnd);
        descriptors_.put(model::IndexType::None);

        matrixGroups_.put<std::uint16_t>(0);
        matrixGroups_.put<std::uint16_t>(1);
        matrixGroups_.put<std::uint32_t>(0);
        const std::size_t start = lists_.size();
        writeDrawList(mesh, attributes);
        draws_.put<std::uint32_t>(lists_.size() - start);
        draws_.put<std::uint32_t>(start);
    }

    void writeDrawList(const Mesh& mesh, const std::vector<std::uint32_t>& attributes) {
        for (std::size_t first = 0; first < mesh.vertices.size(); first += kMaxListVertices) {
            const std::size_t count = std::min(kMaxListVertices, mesh.vertices.size() - first);
            lists_.put(model::Primitive::Triangles);
            lists_.put<std::uint16_t>(count);
            for (std::size_t index = first; index < first + count; ++index) {
                for (const std::uint32_t id : attributes) {
                    lists_.put<std::uint16_t>(
                        pools_[id].add(attributeValue(mesh.vertices[index], id)));
                }
            }
        }
        lists_.align(model::kAlignment);
    }

    [[nodiscard]] Bytes writeShapes() const {
        Writer matrices;
        matrices.put<std::uint16_t>(0);
        const Writer names;
        const std::array<const Writer*, 8> tables{&records_, &ids_,   &names,         &descriptors_,
                                                  &matrices, &lists_, &matrixGroups_, &draws_};
        Writer block = beginBlock("SHP1");
        block.put<std::uint16_t>(model_.meshes.size());
        block.put<std::uint16_t>(0xFFFF);
        std::size_t slot = block.size();
        block.fill(tables.size() * 4);
        for (const Writer* table : tables) {
            block.align(model::kAlignment);
            if (table->size() != 0) {
                block.patch<std::uint32_t>(slot, block.size());
                block.putBytes(table->view());
            }
            slot += 4;
        }
        return finishBlock(std::move(block));
    }

    [[nodiscard]] Bytes writeInfo() const {
        Writer block = beginBlock("INF1");
        block.put<std::uint16_t>(0);
        block.put<std::uint16_t>(0xFFFF);
        block.put<std::uint32_t>(model_.meshes.size());
        block.put<std::uint32_t>(pools_[attribute::kPosition].count());
        block.put<std::uint32_t>(0x18);
        const auto node = [&](HierarchyNode kind, std::size_t index) {
            block.put(kind);
            block.put<std::uint16_t>(index);
        };
        node(HierarchyNode::Joint, 0);
        for (std::size_t index = 0; index < model_.meshes.size(); ++index) {
            node(HierarchyNode::Open, 0);
            node(HierarchyNode::Material, index);
            node(HierarchyNode::Open, 0);
            node(HierarchyNode::Shape, index);
        }
        for (std::size_t index = 0; index < model_.meshes.size() * 2; ++index) {
            node(HierarchyNode::Close, 0);
        }
        node(HierarchyNode::End, 0);
        return finishBlock(std::move(block));
    }

    [[nodiscard]] Bytes writeVertices() const {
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
                block.put(model::ColorType::RGBA8);
            } else {
                block.put(model::NumberType::F32);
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
            block.align(model::kAlignment);
            block.patch<std::uint32_t>(model::arrayField(id), block.size());
            block.putBytes(pools_[id].view());
        }
        return finishBlock(std::move(block));
    }

    static Bytes writeEnvelopes() {
        Writer block = beginBlock("EVP1");
        block.put<std::uint16_t>(0);
        block.put<std::uint16_t>(0xFFFF);
        block.fill(16);
        return finishBlock(std::move(block));
    }

    static Bytes writeDraw() {
        Writer block = beginBlock("DRW1");
        block.put<std::uint16_t>(1);
        block.put<std::uint16_t>(0xFFFF);
        block.put<std::uint32_t>(0x14);
        block.put<std::uint32_t>(0x16);
        block.fill(4);
        return finishBlock(std::move(block));
    }

    [[nodiscard]] Bytes writeJoint() const {
        Writer block = beginBlock("JNT1");
        block.put<std::uint16_t>(1);
        block.put<std::uint16_t>(0xFFFF);
        block.put<std::uint32_t>(kJointStart);
        block.put<std::uint32_t>(kJointStart + kJointSize);
        block.put<std::uint32_t>(kJointStart + kJointSize + 4);
        block.put<std::uint16_t>(0);
        block.put<std::uint16_t>(0x00FF);
        block.put(Vec3{1, 1, 1});
        block.fill(6);
        block.put<std::uint16_t>(0xFFFF);
        block.put(Vec3{});
        writeBounds(bounds_, block);
        block.put<std::uint16_t>(0);
        block.put<std::uint16_t>(0xFFFF);
        block.putBytes(model::writeNames({"world_root"}));
        return finishBlock(std::move(block));
    }

    const Model& model_;
    std::vector<Material> materials_;
    std::set<std::size_t> used_;
    std::array<VertexPool, attribute::kCount> pools_;
    Bounds bounds_;
    Writer records_, ids_, descriptors_, matrixGroups_, lists_, draws_;
};

}  // namespace

Bytes Model::write() const { return ModelWriter(*this).write(); }

}  // namespace stagekit
