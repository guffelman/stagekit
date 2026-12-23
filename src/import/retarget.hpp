#pragma once

#include <span>
#include <vector>

#include "import/gltf_motion.hpp"
#include "stagekit/formats/skeleton.hpp"

namespace stagekit::importer {

using NodePoses = std::vector<std::vector<NodePose>>;

[[nodiscard]] NodePoses retarget(const Motion& motion, const Skeleton& skeleton,
                                 std::span<const float> times);

}  // namespace stagekit::importer
