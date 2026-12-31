#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <stdexcept>

#include "formats/model_blocks.hpp"

namespace stagekit {
namespace {

using model::ColorType;
using model::HierarchyNode;
using model::IndexType;
using model::NumberType;
using model::Primitive;
namespace attribute = model::attribute;

using model::kMatrixSlots;
using model::kSkinnedShape;

constexpr std::uint16_t kSameMatrix = 0xFFFF;
constexpr std::size_t kShapeSize = 0x28;
constexpr std::size_t kMostCorners = 1U << 21U;

enum class ShapeTable : std::uint8_t {
    Shapes = 0x0C,
    Ids = 0x10,
    Attributes = 0x18,
    Matrices = 0x1C,
    DrawLists = 0x20,
    MatrixGroups = 0x24,
    Draws = 0x28,
};

struct AttributeArray {
    std::size_t offset = 0;
    bool full = true;
    std::uint32_t type = 0;
    float scale = 1;
};

struct AttributeDesc {
    std::uint32_t attribute;
    IndexType type;
};

struct Corner {
    Vertex vertex;
    std::uint16_t matrix = 0;
};

class ModelReader {
public:
    explicit ModelReader(ByteView data) : file_(data) {}

    Model read() {
        findBlocks();
        Model out;
        if (blocks_.contains("TEX1")) {
            out.textures = model::readTextures(block("TEX1"));
        }
        out.materials = model::readMaterials(block("MAT3"));
        readArrays();
        std::optional<Reader> envelopes;
        if (blocks_.contains("EVP1")) {
            envelopes = block("EVP1");
        }
        out.skeleton = model::readSkeleton(block("JNT1"), envelopes, block("DRW1"));
        readHierarchy(out.skeleton);
        matrices_ = out.skeleton.drawMatrices(out.skeleton.jointMatrices(out.skeleton.rest()));
        shapes_ = block("SHP1");
        std::size_t corners = 0;
        for (const Node& node : nodes_) {
            if (node.material >= out.materials.size()) {
                fail("the model uses material {} of {}", node.material, out.materials.size());
            }
            out.meshes.push_back(readShape(node.shape));
            corners += out.meshes.back().vertices.size();
            if (corners > kMostCorners) {
                fail("the model has too many triangles");
            }
            out.meshes.back().material = node.material;
            out.meshes.back().shape = node.shape;
            out.meshes.back().joint = node.joint;
        }
        return out;
    }

private:
    struct Node {
        std::size_t material;
        std::size_t shape;
        std::size_t joint;
    };

    [[nodiscard]] Reader block(const std::string& tag) const {
        const auto found = blocks_.find(tag);
        if (found == blocks_.end()) {
            fail("the model has no {} block", tag);
        }
        return Reader(found->second);
    }

    void findBlocks() {
        for (const model::Block& found : model::blocksOf(file_)) {
            blocks_.emplace(found.tag, found.data);
        }
    }

    void readArrays() {
        vertices_ = block("VTX1");
        for (std::size_t format = vertices_.at<std::uint32_t>(8);; format += 16) {
            const auto id = vertices_.at<std::uint32_t>(format);
            if (id == attribute::kEnd) {
                return;
            }
            if (id >= attribute::kPosition && id < attribute::kCount) {
                const int fraction = vertices_.at<std::uint8_t>(format + 12);
                arrays_[id] = {vertices_.at<std::uint32_t>(model::arrayField(id)),
                               vertices_.at<std::uint32_t>(format + 4) != 0,
                               vertices_.at<std::uint32_t>(format + 8),
                               std::ldexp(1.0F, -fraction)};
            }
        }
    }

    void readHierarchy(Skeleton& skeleton) {
        const Reader info = block("INF1");
        skeleton.flags = info.at<std::uint16_t>(model::kCountAt);
        std::vector<bool> placed(skeleton.joints.size());
        std::vector<std::optional<std::size_t>> stack;
        std::optional<std::size_t> joint;
        std::size_t material = 0;
        for (std::size_t at = info.at<std::uint32_t>(0x14);; at += 4) {
            const std::size_t value = info.at<std::uint16_t>(at + 2);
            switch (static_cast<HierarchyNode>(info.at<std::uint16_t>(at))) {
                case HierarchyNode::End: return;
                case HierarchyNode::Open: stack.push_back(joint); break;
                case HierarchyNode::Close:
                    if (stack.empty()) {
                        fail("the model hierarchy is unbalanced");
                    }
                    joint = stack.back();
                    stack.pop_back();
                    break;
                case HierarchyNode::Joint:
                    if (placed.at(value)) {
                        fail("the model uses a joint twice");
                    }
                    placed[value] = true;
                    skeleton.joints.at(value).parent = stack.empty() ? std::nullopt : stack.back();
                    skeleton.order.push_back(value);
                    joint = value;
                    break;
                case HierarchyNode::Material: material = value; break;
                case HierarchyNode::Shape:
                    nodes_.push_back({material, value, joint.value_or(0)});
                    break;
                default: fail("the model hierarchy has an unknown node");
            }
        }
    }

    [[nodiscard]] float number(const AttributeArray& array, std::size_t index) const {
        const auto at = [&](std::size_t size) { return array.offset + index * size; };
        switch (static_cast<NumberType>(array.type)) {
            case NumberType::U8: return vertices_.at<std::uint8_t>(at(1)) * array.scale;
            case NumberType::S8: return vertices_.at<std::int8_t>(at(1)) * array.scale;
            case NumberType::U16: return vertices_.at<std::uint16_t>(at(2)) * array.scale;
            case NumberType::S16: return vertices_.at<std::int16_t>(at(2)) * array.scale;
            case NumberType::F32: return vertices_.at<float>(at(4));
            default: fail("vertex number format {} is not known", array.type);
        }
    }

    [[nodiscard]] Color color(const AttributeArray& array, std::size_t index) const {
        const auto type = static_cast<ColorType>(array.type);
        if (type != ColorType::RGB8 && type != ColorType::RGBX8 && type != ColorType::RGBA8) {
            fail("vertex color format {} is not supported", array.type);
        }
        const std::size_t size = type == ColorType::RGB8 ? 3 : 4;
        const ByteView bytes = vertices_.slice(array.offset + index * size, size);
        return {bytes[0], bytes[1], bytes[2],
                type == ColorType::RGBA8 ? bytes[3] : std::uint8_t{255}};
    }

    void setAttribute(Vertex& vertex, std::uint32_t id, std::size_t index) const {
        const AttributeArray& array = arrays_[id];
        if (id == attribute::kPosition) {
            const std::size_t first = index * (array.full ? 3 : 2);
            vertex.position = {number(array, first), number(array, first + 1),
                               array.full ? number(array, first + 2) : 0.0F};
        } else if (id == attribute::kNormal) {
            vertex.normal = {number(array, index * 3), number(array, index * 3 + 1),
                             number(array, index * 3 + 2)};
        } else if (id < attribute::kUv0) {
            vertex.colors[id - attribute::kColor0] = color(array, index);
        } else {
            const std::size_t first = index * (array.full ? 2 : 1);
            vertex.uvs[id - attribute::kUv0] = {number(array, first),
                                                array.full ? number(array, first + 1) : 0.0F};
        }
    }

    [[nodiscard]] std::vector<AttributeDesc> readAttributes(std::size_t offset, Mesh& mesh) const {
        std::vector<AttributeDesc> out;
        for (;; offset += 8) {
            const auto id = shapes_.at<std::uint32_t>(offset);
            if (id == attribute::kEnd) {
                return out;
            }
            if (id >= attribute::kCount) {
                fail("vertex attribute {} is not known", id);
            }
            out.push_back({id, static_cast<IndexType>(shapes_.at<std::uint32_t>(offset + 4))});
            if (id >= attribute::kUv0) {
                mesh.hasUvs[id - attribute::kUv0] = true;
            } else if (id >= attribute::kColor0) {
                mesh.hasColors[id - attribute::kColor0] = true;
            } else if (id == attribute::kNormal) {
                mesh.hasNormals = true;
            } else if (id >= attribute::kUvMatrix0 && id < attribute::kPosition) {
                mesh.hasUvMatrices[id - attribute::kUvMatrix0] = true;
            }
        }
    }

    using Slots = std::array<std::size_t, kMatrixSlots>;

    [[nodiscard]] std::size_t table(ShapeTable field) const {
        return shapes_.at<std::uint32_t>(static_cast<std::size_t>(field));
    }

    [[nodiscard]] Mesh readShape(std::size_t index) const {
        const std::size_t id = shapes_.at<std::uint16_t>(table(ShapeTable::Ids) + index * 2);
        const std::size_t shape = table(ShapeTable::Shapes) + id * kShapeSize;
        const bool skinned = shapes_.at<std::uint8_t>(shape) == kSkinnedShape;
        const std::size_t groups = shapes_.at<std::uint16_t>(shape + 2);
        const std::size_t matrixGroups =
            table(ShapeTable::MatrixGroups) + shapes_.at<std::uint16_t>(shape + 6) * 8U;
        const std::size_t draws =
            table(ShapeTable::Draws) + shapes_.at<std::uint16_t>(shape + 8) * 8U;
        Mesh mesh;
        mesh.matrixType = shapes_.at<std::uint8_t>(shape);
        const std::vector<AttributeDesc> attributes = readAttributes(
            table(ShapeTable::Attributes) + shapes_.at<std::uint16_t>(shape + 4), mesh);
        if (attributes.empty()) {
            fail("a shape of the model has no attributes");
        }
        Slots slots{};
        for (std::size_t group = 0; group < groups; ++group) {
            readMatrixGroup(matrixGroups + group * 8, skinned, slots);
            const std::size_t draw = draws + group * 8;
            const std::size_t list =
                table(ShapeTable::DrawLists) + shapes_.at<std::uint32_t>(draw + 4);
            readPrimitives(shapes_.slice(list, shapes_.at<std::uint32_t>(draw)), attributes, slots,
                           mesh);
        }
        return mesh;
    }

    void readMatrixGroup(std::size_t group, bool skinned, Slots& slots) const {
        if (!skinned) {
            slots.fill(shapes_.at<std::uint16_t>(group));
            return;
        }
        const std::size_t count = shapes_.at<std::uint16_t>(group + 2);
        const std::size_t first =
            table(ShapeTable::Matrices) + std::size_t{shapes_.at<std::uint32_t>(group + 4)} * 2;
        for (std::size_t index = 0; index < std::min(count, kMatrixSlots); ++index) {
            const auto matrix = shapes_.at<std::uint16_t>(first + index * 2);
            if (matrix != kSameMatrix) {
                slots[index] = matrix;
            }
        }
    }

    void readPrimitives(ByteView list, const std::vector<AttributeDesc>& attributes,
                        const Slots& slots, Mesh& mesh) const {
        const Reader in(list);
        std::size_t at = 0;
        while (at < in.size()) {
            const unsigned command = in.at<std::uint8_t>(at++) & 0xF8U;
            if (command == 0) {
                continue;
            }
            const std::size_t count = in.at<std::uint16_t>(at);
            at += 2;
            std::vector<Corner> corners;
            for (std::size_t index = 0; index < count; ++index) {
                corners.push_back(readVertex(in, at, attributes, slots));
            }
            addTriangles(static_cast<Primitive>(command), corners, mesh);
            if (mesh.vertices.size() > kMostCorners) {
                fail("the model has too many triangles");
            }
        }
    }

    Corner readVertex(const Reader& in, std::size_t& at,
                      const std::vector<AttributeDesc>& attributes, const Slots& slots) const {
        Vertex vertex;
        std::size_t slot = 0;
        for (const auto& [id, type] : attributes) {
            std::size_t value = 0;
            if (type == IndexType::Index16) {
                value = in.at<std::uint16_t>(at);
                at += 2;
            } else {
                value = in.at<std::uint8_t>(at++);
            }
            if (id == attribute::kMatrixIndex) {
                slot = value / model::kMatrixRows;
            } else if (id >= attribute::kPosition) {
                if (type < IndexType::Index8) {
                    fail("the model stores vertices directly, which is not supported");
                }
                setAttribute(vertex, id, value);
            }
        }
        const std::size_t index = slots.at(slot);
        const Matrix& matrix = matrices_.at(index);
        vertex.position = matrix.point(vertex.position);
        vertex.normal = normalized(matrix.direction(vertex.normal));
        return {vertex, static_cast<std::uint16_t>(index)};
    }

    static void addTriangles(Primitive primitive, const std::vector<Corner>& in, Mesh& out) {
        const auto add = [&](std::size_t a, std::size_t b, std::size_t c) {
            for (const std::size_t corner : {a, b, c}) {
                out.vertices.push_back(in[corner].vertex);
                out.matrixIndices.push_back(in[corner].matrix);
            }
        };
        switch (primitive) {
            case Primitive::Quads:
                for (std::size_t i = 0; i + 3 < in.size(); i += 4) {
                    add(i, i + 1, i + 2);
                    add(i, i + 2, i + 3);
                }
                break;
            case Primitive::Triangles:
                for (std::size_t i = 0; i + 2 < in.size(); i += 3) {
                    add(i, i + 1, i + 2);
                }
                break;
            case Primitive::Strip:
                for (std::size_t i = 0; i + 2 < in.size(); ++i) {
                    add(i + i % 2, i + 1 - i % 2, i + 2);
                }
                break;
            case Primitive::Fan:
                for (std::size_t i = 1; i + 1 < in.size(); ++i) {
                    add(0, i, i + 1);
                }
                break;
            default: fail("drawing command {:#x} is not known", static_cast<unsigned>(primitive));
        }
    }

    ByteView file_;
    std::map<std::string, ByteView> blocks_;
    Reader vertices_{ByteView{}};
    Reader shapes_{ByteView{}};
    std::array<AttributeArray, attribute::kCount> arrays_{};
    std::vector<Matrix> matrices_;
    std::vector<Node> nodes_;
};

}  // namespace

Model Model::read(ByteView data) {
    try {
        return ModelReader(data).read();
    } catch (const std::out_of_range&) {
        fail("the model has an index out of range");
    }
}

Bounds Model::bounds() const {
    Bounds out;
    for (const Mesh& mesh : meshes) {
        for (const Vertex& vertex : mesh.vertices) {
            out.add(vertex.position);
        }
    }
    return out;
}

std::size_t Model::triangleCount() const {
    std::size_t total = 0;
    for (const Mesh& mesh : meshes) {
        total += mesh.vertices.size() / 3;
    }
    return total;
}

}  // namespace stagekit
