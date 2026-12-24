#include <algorithm>

#include "formats/model_blocks.hpp"

namespace stagekit::model {
namespace {

std::vector<Joint> readJoints(const Reader& block) {
    const std::vector<std::string> names = readNames(block, block.at<std::uint32_t>(0x14));
    const std::size_t records = block.at<std::uint32_t>(0x0C);
    const std::size_t ids = block.at<std::uint32_t>(0x10);
    std::vector<Joint> out(block.at<std::uint16_t>(kCountAt));
    for (std::size_t index = 0; index < out.size(); ++index) {
        const std::size_t at =
            records + block.at<std::uint16_t>(ids + index * 2) * kJointRecordSize;
        Joint& joint = out[index];
        joint.name = index < names.size() ? names[index] : std::string();
        std::ranges::copy(block.slice(at, kJointRecordSize), joint.record.begin());
        joint.rest.scale = block.vec3(at + 0x04);
        joint.rest.position = block.vec3(at + 0x18);
        for (std::size_t axis = 0; axis < 3; ++axis) {
            joint.rest.angle[axis] = block.at<std::int16_t>(at + 0x10 + axis * 2);
        }
    }
    return out;
}

std::vector<std::vector<Weight>> readEnvelopes(const Reader& block) {
    const std::size_t counts = block.at<std::uint32_t>(0x0C);
    const std::size_t joints = block.at<std::uint32_t>(0x10);
    const std::size_t amounts = block.at<std::uint32_t>(0x14);
    std::vector<std::vector<Weight>> out(block.at<std::uint16_t>(kCountAt));
    std::size_t item = 0;
    for (std::size_t index = 0; index < out.size(); ++index) {
        const std::size_t end = item + block.at<std::uint8_t>(counts + index);
        for (; item < end; ++item) {
            out[index].push_back(
                {block.at<std::uint16_t>(joints + item * 2), block.at<float>(amounts + item * 4)});
        }
    }
    return out;
}

std::vector<Matrix> readInverseBinds(const Reader& block, std::size_t count) {
    std::vector<Matrix> out;
    std::size_t at = block.at<std::uint32_t>(0x18);
    for (std::size_t joint = 0; joint < count; ++joint) {
        std::array<float, 12> cells{};
        for (float& cell : cells) {
            cell = block.at<float>(at);
            at += 4;
        }
        out.emplace_back(cells);
    }
    return out;
}

std::vector<DrawMatrix> readDrawList(const Reader& block, std::size_t joints,
                                     const std::vector<std::vector<Weight>>& weights) {
    const std::size_t flags = block.at<std::uint32_t>(0x0C);
    const std::size_t targets = block.at<std::uint32_t>(0x10);
    std::vector<DrawMatrix> out;
    for (std::size_t index = 0; index < block.at<std::uint16_t>(kCountAt); ++index) {
        const std::size_t target = block.at<std::uint16_t>(targets + index * 2);
        const bool blended = block.at<std::uint8_t>(flags + index) != 0;
        if (target >= (blended ? weights.size() : joints)) {
            continue;
        }
        out.resize(index + 1, DrawMatrix{{Weight{}}, false});
        out[index] =
            blended ? DrawMatrix{weights[target], true} : DrawMatrix{{Weight{target, 1}}, false};
    }
    return out;
}

}  // namespace

Skeleton readSkeleton(const Reader& joints, const std::optional<Reader>& envelopes,
                      const Reader& draw) {
    Skeleton out;
    out.joints = readJoints(joints);
    std::vector<std::vector<Weight>> weights;
    if (envelopes) {
        weights = readEnvelopes(*envelopes);
        if (!weights.empty()) {
            out.inverseBinds = readInverseBinds(*envelopes, out.joints.size());
        }
    }
    out.drawList = readDrawList(draw, out.joints.size(), weights);
    for (const DrawMatrix& matrix : out.drawList) {
        for (const Weight& weight : matrix.weights) {
            if (weight.joint >= out.joints.size()) {
                fail("the model hangs on joint {} of {}", weight.joint, out.joints.size());
            }
        }
    }
    return out;
}

}  // namespace stagekit::model
