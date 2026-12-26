#include <algorithm>
#include <numeric>
#include <set>

#include "formats/model_blocks.hpp"
#include "formats/shape_writer.hpp"
#include "stagekit/formats/plain_material.hpp"

namespace stagekit {
namespace {

using model::HierarchyNode;

constexpr std::uint32_t kNodesAt = 0x18;

Bytes assemble(const std::vector<Bytes>& blocks) {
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

void checkMeshes(const Model& model) {
    if (model.triangleCount() == 0) {
        fail("the model has nothing to draw");
    }
    if (model.meshes.size() > Model::kMaxMeshes) {
        fail("a model has {} shapes, the limit is {}", model.meshes.size(), Model::kMaxMeshes);
    }
    for (const Mesh& mesh : model.meshes) {
        if (mesh.material >= model.materials.size()) {
            fail("a mesh uses material {} of {}", mesh.material, model.materials.size());
        }
    }
}

struct DrawItem {
    std::size_t joint;
    std::size_t material;
    std::size_t shape;
};

class HierarchyWriter {
public:
    HierarchyWriter(const Skeleton& skeleton, std::span<const DrawItem> items)
        : skeleton_(skeleton), items_(items) {}

    Bytes write(std::size_t groups, std::size_t positions) {
        block_.put<std::uint16_t>(skeleton_.flags);
        block_.put<std::uint16_t>(0xFFFF);
        block_.put<std::uint32_t>(groups);
        block_.put<std::uint32_t>(positions);
        block_.put<std::uint32_t>(kNodesAt);
        for (const std::size_t joint : skeleton_.order) {
            if (!skeleton_.joints[joint].parent) {
                addJoint(joint);
            }
        }
        node(HierarchyNode::End, 0);
        return model::finishBlock(std::move(block_));
    }

private:
    void node(HierarchyNode kind, std::size_t index) {
        block_.put(kind);
        block_.put<std::uint16_t>(index);
    }

    void addJoint(std::size_t joint) {
        node(HierarchyNode::Joint, joint);
        std::size_t open = 0;
        for (const DrawItem& item : items_) {
            if (item.joint != joint) {
                continue;
            }
            node(HierarchyNode::Open, 0);
            node(HierarchyNode::Material, item.material);
            node(HierarchyNode::Open, 0);
            node(HierarchyNode::Shape, item.shape);
            open += 2;
        }
        for (; open != 0; --open) {
            node(HierarchyNode::Close, 0);
        }
        addChildren(joint);
    }

    void addChildren(std::size_t joint) {
        bool opened = false;
        for (const std::size_t child : skeleton_.order) {
            if (skeleton_.joints[child].parent != joint) {
                continue;
            }
            if (!std::exchange(opened, true)) {
                node(HierarchyNode::Open, 0);
            }
            addJoint(child);
        }
        if (opened) {
            node(HierarchyNode::Close, 0);
        }
    }

    const Skeleton& skeleton_;
    std::span<const DrawItem> items_;
    Writer block_ = model::beginBlock("INF1");
};

model::TriangleOrder orderOf(const Material& material) {
    return isTranslucent(material) ? model::TriangleOrder::Kept : model::TriangleOrder::Free;
}

Bytes writeModel(const Skeleton& skeleton, const model::ShapeWriter& shapes,
                 std::span<const DrawItem> items, const std::vector<Material>& materials,
                 const std::vector<Texture>& textures) {
    return assemble(
        {HierarchyWriter(skeleton, items).write(shapes.groupCount(), shapes.positionCount()),
         shapes.writeVertices(), model::writeEnvelopes(skeleton), model::writeDraw(skeleton),
         model::writeJoints(skeleton), shapes.writeShapes(), model::writeMaterials(materials),
         model::writeTextures(textures)});
}

}  // namespace

Bytes Model::write() const {
    checkMeshes(*this);
    model::ShapeWriter shapes({});
    std::vector<DrawItem> items;
    std::vector<Material> own;
    std::set<std::size_t> used;
    for (const Mesh& mesh : meshes) {
        items.push_back({0, own.size(), own.size()});
        own.push_back(materials[mesh.material]);
        if (!used.insert(mesh.material).second) {
            own.back().name += std::format("_{}", own.size() - 1);
        }
        shapes.add(mesh, orderOf(materials[mesh.material]));
    }
    return writeModel(model::singleJoint(shapes.bounds()), shapes, items, own, textures);
}

Bytes Model::writeSkinned() const {
    checkMeshes(*this);
    const std::vector<Matrix> matrices =
        skeleton.drawMatrices(skeleton.jointMatrices(skeleton.rest()));
    if (std::ranges::any_of(matrices, [](const Matrix& m) { return m.determinant() == 0; })) {
        fail("a joint of this model is scaled to nothing, so its shapes cannot be replaced");
    }
    model::ShapeWriter shapes(matrices);
    std::vector<std::size_t> order(meshes.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::stable_sort(order, {}, [&](std::size_t index) { return meshes[index].shape; });
    std::vector<DrawItem> items(meshes.size());
    for (std::size_t shape = 0; shape < order.size(); ++shape) {
        const Mesh& mesh = meshes[order[shape]];
        shapes.add(mesh, orderOf(materials[mesh.material]));
        items[order[shape]] = {mesh.joint, mesh.material, shape};
    }
    return writeModel(skeleton, shapes, items, materials, textures);
}

Bytes Model::writeOver(ByteView original) const {
    std::vector<Bytes> blocks;
    for (const auto& [tag, data] : model::blocksOf(original)) {
        if (tag == "MAT3") {
            blocks.push_back(model::writeMaterials(materials));
        } else if (tag == "TEX1") {
            blocks.push_back(model::writeTextures(textures));
        } else if (tag != "MDL3") {
            blocks.emplace_back(data.begin(), data.end());
        }
    }
    return assemble(blocks);
}

}  // namespace stagekit
