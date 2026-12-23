#include "stagekit/formats/skeleton.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "stagekit/utility/error.hpp"

namespace stagekit {

Matrix JointPose::matrix() const {
    std::array<float, 3> sine{};
    std::array<float, 3> cosine{};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const float radians = static_cast<float>(angle[axis]) * std::numbers::pi_v<float> / 32768;
        sine[axis] = std::sin(radians);
        cosine[axis] = std::cos(radians);
    }
    const auto [sx, sy, sz] = sine;
    const auto [cx, cy, cz] = cosine;
    const Vec3 x{scale.x * cy * cz, scale.x * cy * sz, scale.x * -sy};
    const Vec3 y{scale.y * (sx * sy * cz - cx * sz), scale.y * (sx * sy * sz + cx * cz),
                 scale.y * sx * cy};
    const Vec3 z{scale.z * (cx * sy * cz + sx * sz), scale.z * (cx * sy * sz - sx * cz),
                 scale.z * cx * cy};
    return Matrix(x, y, z, position);
}

std::vector<JointPose> Skeleton::rest() const {
    std::vector<JointPose> out;
    out.reserve(joints.size());
    for (const Joint& joint : joints) {
        out.push_back(joint.rest);
    }
    return out;
}

std::optional<std::size_t> Skeleton::find(std::string_view joint) const {
    const auto found = std::ranges::find(joints, joint, &Joint::name);
    if (found == joints.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - joints.begin());
}

std::vector<Matrix> Skeleton::jointMatrices(std::span<const JointPose> pose) const {
    if (pose.size() != joints.size()) {
        fail("a pose for {} joints does not fit a skeleton of {}", pose.size(), joints.size());
    }
    std::vector<Matrix> out(joints.size());
    for (const std::size_t index : order) {
        const Matrix local = pose[index].matrix();
        const auto parent = joints[index].parent;
        out[index] = parent ? out[*parent] * local : local;
    }
    return out;
}

std::vector<Matrix> Skeleton::drawMatrices(std::span<const Matrix> matrices) const {
    std::vector<Matrix> out;
    out.reserve(drawList.size());
    for (const DrawMatrix& draw : drawList) {
        if (!draw.blended) {
            out.push_back(matrices[draw.weights.front().joint]);
            continue;
        }
        std::array<float, 12> sum{};
        for (const Weight& weight : draw.weights) {
            const Matrix part = matrices[weight.joint] * inverseBinds.at(weight.joint);
            for (std::size_t cell = 0; cell < sum.size(); ++cell) {
                sum[cell] += part.cells()[cell] * weight.amount;
            }
        }
        out.emplace_back(sum);
    }
    return out;
}

std::vector<Matrix> Skeleton::skinMatrices(std::span<const JointPose> pose) const {
    std::vector<Matrix> out = drawMatrices(jointMatrices(pose));
    const std::vector<Matrix> bind = drawMatrices(jointMatrices(rest()));
    for (std::size_t index = 0; index < out.size(); ++index) {
        out[index] = out[index] * bind[index].inverse();
    }
    return out;
}

}  // namespace stagekit
