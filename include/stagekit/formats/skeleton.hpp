#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

struct JointPose {
    Vec3 scale{1, 1, 1};
    std::array<std::int16_t, 3> angle{};
    Vec3 position;

    [[nodiscard]] Matrix matrix() const;
};

inline constexpr std::size_t kJointRecordSize = 0x40;

struct Joint {
    std::string name;
    std::array<std::uint8_t, kJointRecordSize> record{};
    std::optional<std::size_t> parent;
    JointPose rest;
};

struct Weight {
    std::size_t joint = 0;
    float amount = 1;
};

struct DrawMatrix {
    std::vector<Weight> weights;
    bool blended = false;
};

struct Skeleton {
    std::uint16_t flags = 0;
    std::vector<Joint> joints;
    std::vector<std::size_t> order;
    std::vector<DrawMatrix> drawList;
    std::vector<Matrix> inverseBinds;

    [[nodiscard]] std::vector<JointPose> rest() const;
    [[nodiscard]] std::optional<std::size_t> find(std::string_view joint) const;
    [[nodiscard]] std::vector<Matrix> jointMatrices(std::span<const JointPose> pose) const;
    [[nodiscard]] std::vector<Matrix> drawMatrices(std::span<const Matrix> matrices) const;
    [[nodiscard]] std::vector<Matrix> skinMatrices(std::span<const JointPose> pose) const;
};

}  // namespace stagekit
