#include <algorithm>

#include "formats/model_blocks.hpp"
#include "formats/shape_writer.hpp"

namespace stagekit::model {
namespace {

constexpr std::size_t kTableCount = 4;
constexpr std::size_t kTablesAt = 0x0C;

void putTables(Writer& block, const std::array<const Writer*, kTableCount>& tables) {
    std::size_t slot = kTablesAt;
    for (const Writer* table : tables) {
        block.align(4);
        block.patch<std::uint32_t>(slot, block.size());
        block.putBytes(table->view());
        slot += 4;
    }
}

Bytes jointRecord(const Joint& joint) {
    Writer out;
    out.putBytes(joint.record);
    const auto put = [&](std::size_t at, const Vec3& v) {
        out.patch<float>(at, v.x);
        out.patch<float>(at + 4, v.y);
        out.patch<float>(at + 8, v.z);
    };
    put(0x04, joint.rest.scale);
    put(0x18, joint.rest.position);
    for (std::size_t axis = 0; axis < joint.rest.angle.size(); ++axis) {
        out.patch<std::int16_t>(0x10 + axis * 2, joint.rest.angle[axis]);
    }
    return out.take();
}

}  // namespace

Skeleton singleJoint(const Bounds& bounds) {
    Writer record;
    record.put<std::uint16_t>(0);
    record.put<std::uint16_t>(0x00FF);
    record.fill(0x12);
    record.put<std::uint16_t>(0xFFFF);
    record.fill(0x0C);
    writeBounds(bounds, record);
    Skeleton out;
    Joint& joint = out.joints.emplace_back();
    joint.name = "world_root";
    std::ranges::copy(record.view(), joint.record.begin());
    out.order = {0};
    out.drawList = {DrawMatrix{{Weight{}}, false}};
    return out;
}

Bytes writeJoints(const Skeleton& skeleton) {
    Writer block = beginBlock("JNT1");
    block.put<std::uint16_t>(skeleton.joints.size());
    block.put<std::uint16_t>(0xFFFF);
    const std::size_t tables = block.size();
    block.fill(12);
    block.patch<std::uint32_t>(tables, block.size());
    std::vector<std::string> names;
    for (const Joint& joint : skeleton.joints) {
        block.putBytes(jointRecord(joint));
        names.push_back(joint.name);
    }
    block.patch<std::uint32_t>(tables + 4, block.size());
    for (std::size_t index = 0; index < names.size(); ++index) {
        block.put<std::uint16_t>(index);
    }
    block.align(4, 0xFF);
    block.patch<std::uint32_t>(tables + 8, block.size());
    block.putBytes(writeNames(names));
    return finishBlock(std::move(block));
}

Bytes writeEnvelopes(const Skeleton& skeleton) {
    Writer counts, joints, amounts, binds;
    std::size_t blended = 0;
    for (const DrawMatrix& draw : skeleton.drawList) {
        if (!draw.blended) {
            continue;
        }
        ++blended;
        counts.put<std::uint8_t>(draw.weights.size());
        for (const Weight& weight : draw.weights) {
            joints.put<std::uint16_t>(weight.joint);
            amounts.put<float>(weight.amount);
        }
    }
    Writer block = beginBlock("EVP1");
    block.put<std::uint16_t>(blended);
    block.put<std::uint16_t>(0xFFFF);
    block.fill(kTableCount * 4);
    if (blended != 0) {
        for (const Matrix& bind : skeleton.inverseBinds) {
            for (const float cell : bind.cells()) {
                binds.put<float>(cell);
            }
        }
        putTables(block, {&counts, &joints, &amounts, &binds});
    }
    return finishBlock(std::move(block));
}

Bytes writeDraw(const Skeleton& skeleton) {
    const auto& list = skeleton.drawList;
    if (!std::ranges::is_sorted(list, {}, &DrawMatrix::blended)) {
        fail("the model blends joints before it uses single ones");
    }
    const auto blended =
        static_cast<std::size_t>(std::ranges::count(list, true, &DrawMatrix::blended));
    const std::size_t rigid = list.size() - blended;
    // The game subtracts the blended matrices from the count, so files hold them twice.
    const std::size_t count = list.size() + blended;
    Writer block = beginBlock("DRW1");
    block.put<std::uint16_t>(count);
    block.put<std::uint16_t>(0xFFFF);
    const std::size_t tables = block.size();
    block.fill(8);
    block.patch<std::uint32_t>(tables, block.size());
    block.fill(rigid, 0);
    block.fill(count - rigid, 1);
    block.align(2);
    block.patch<std::uint32_t>(tables + 4, block.size());
    for (std::size_t index = 0; index < rigid; ++index) {
        block.put<std::uint16_t>(list[index].weights.front().joint);
    }
    for (std::size_t index = 0; index < count - rigid; ++index) {
        block.put<std::uint16_t>(index);
    }
    return finishBlock(std::move(block));
}

}  // namespace stagekit::model
