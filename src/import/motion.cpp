#include "stagekit/import/motion.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "formats/animation_blocks.hpp"
#include "import/gltf_file.hpp"
#include "import/gltf_motion.hpp"
#include "import/retarget.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

using importer::Motion;
using importer::MotionNode;
using importer::NodePose;
using importer::NodePoses;
using importer::Quaternion;

constexpr float kHalfTurn = 32768;
constexpr double kGimbalLock = 1e-4;
constexpr float kMaxOffset = 0.02F;

struct Tolerance {
    float angle = 0;
    float position = 0;
};

constexpr Tolerance kExact{4, 0.002F};
constexpr Tolerance kClose{45, 0.05F};
constexpr float kScaleTolerance = 0.0005F;
constexpr std::size_t kMaxFrames = 32767;

using Angles = std::array<float, 3>;

float toAngleUnits(double radians) {
    return static_cast<float>(radians / std::numbers::pi * kHalfTurn);
}

Angles toAngles(const Quaternion& rotation, const Angles& last) {
    const auto [x, y, z, w] = rotation;
    const double sine = 2 * (w * y - x * z);
    const double flatX = 1 - 2 * (y * y + z * z);
    const double flatY = 2 * (x * y + w * z);
    const double flat = std::hypot(flatX, flatY);
    if (flat < kGimbalLock) {
        const float roll = toAngleUnits(2 * std::atan2(x, w));
        if (sine > 0) {
            return {roll + last[2], kHalfTurn / 2, last[2]};
        }
        return {roll - last[2], -kHalfTurn / 2, last[2]};
    }
    return {toAngleUnits(std::atan2(2 * (y * z + w * x), 1 - 2 * (x * x + y * y))),
            toAngleUnits(std::atan2(sine, flat)), toAngleUnits(std::atan2(flatY, flatX))};
}

Angles unwind(Angles angles, const Angles& last) {
    for (std::size_t axis = 0; axis < angles.size(); ++axis) {
        angles[axis] += std::round((last[axis] - angles[axis]) / (2 * kHalfTurn)) * 2 * kHalfTurn;
    }
    return angles;
}

float distance(const Angles& a, const Angles& b) {
    float out = 0;
    for (std::size_t axis = 0; axis < a.size(); ++axis) {
        out += std::abs(a[axis] - b[axis]);
    }
    return out;
}

Angles closestAngles(const Angles& angles, const Angles& last) {
    const Angles same = unwind(angles, last);
    const Angles other =
        unwind({angles[0] + kHalfTurn, kHalfTurn - angles[1], angles[2] + kHalfTurn}, last);
    return distance(other, last) < distance(same, last) ? other : same;
}

class JointSampler {
public:
    JointSampler(const std::vector<NodePose>& poses, const JointPose& rest) {
        Angles last{};
        std::ranges::copy(rest.angle, last.begin());
        for (const NodePose& pose : poses) {
            last = closestAngles(toAngles(pose.rotation, last), last);
            put(positions_, pose.position);
            put(scales_, pose.scale);
            put(angles_, {last[0], last[1], last[2]});
        }
    }

    [[nodiscard]] std::pair<float, float> angleRange() const {
        std::pair<float, float> out;
        for (const std::vector<float>& samples : angles_) {
            const auto [low, high] = std::ranges::minmax(samples);
            out = {std::min(out.first, low), std::max(out.second, high)};
        }
        return out;
    }

    [[nodiscard]] std::array<AxisTracks, 3> tracks(float angleStep,
                                                   const Tolerance& tolerance) const {
        std::array<AxisTracks, 3> out;
        for (std::size_t axis = 0; axis < out.size(); ++axis) {
            out[axis] = {Track::fit(scales_[axis], kScaleTolerance),
                         Track::fit(angles_[axis], std::max(tolerance.angle, angleStep), angleStep),
                         Track::fit(positions_[axis], tolerance.position)};
        }
        return out;
    }

private:
    using Samples = std::array<std::vector<float>, 3>;

    static void put(Samples& out, const Vec3& value) {
        out[0].push_back(value.x);
        out[1].push_back(value.y);
        out[2].push_back(value.z);
    }

    Samples positions_;
    Samples angles_;
    Samples scales_;
};

using Matches = std::vector<const MotionNode*>;

Matches matchJoints(const Motion& motion, const Skeleton& skeleton) {
    Matches out;
    for (const Joint& joint : skeleton.joints) {
        const auto found = std::ranges::find_if(motion.nodes, [&](const MotionNode& node) {
            return node.name == joint.name && node.isAnimated();
        });
        out.push_back(found != motion.nodes.end() ? &*found : nullptr);
    }
    return out;
}

bool sameSkeleton(const Matches& matches, const Skeleton& skeleton) {
    float longest = 0;
    float farthest = 0;
    std::size_t matched = 0;
    for (std::size_t index = 1; index < matches.size(); ++index) {
        const Vec3 rest = skeleton.joints[index].rest.position;
        longest = std::max(longest, length(rest));
        if (matches[index] != nullptr) {
            ++matched;
            farthest =
                std::max(farthest, length(matches[index]->rest.position * kUnitsPerMeter - rest));
        }
    }
    return matched * 2 >= matches.size() - 1 && farthest <= longest * kMaxOffset;
}

NodePoses copyJoints(const Matches& matches, const Skeleton& skeleton,
                     std::span<const float> times) {
    NodePoses out;
    for (std::size_t index = 0; index < matches.size(); ++index) {
        const JointPose& rest = skeleton.joints[index].rest;
        const NodePose bind{rest.position, importer::toQuaternion(rest.angle), rest.scale};
        std::vector<NodePose>& poses = out.emplace_back(times.size(), bind);
        const MotionNode* const node = matches[index];
        if (node == nullptr) {
            continue;
        }
        for (std::size_t frame = 0; frame < times.size(); ++frame) {
            const NodePose pose = node->at(times[frame]);
            if (node->position) {
                poses[frame].position = pose.position * kUnitsPerMeter;
            }
            if (node->rotation) {
                poses[frame].rotation = pose.rotation;
            }
            if (node->scale) {
                poses[frame].scale = pose.scale;
            }
        }
    }
    return out;
}

JointAnimation toAnimation(const NodePoses& poses, const Skeleton& skeleton, bool loops,
                           const Tolerance& tolerance) {
    std::vector<JointSampler> samplers;
    float low = 0;
    float high = 0;
    for (std::size_t index = 0; index < poses.size(); ++index) {
        samplers.emplace_back(poses[index], skeleton.joints[index].rest);
        const auto [min, max] = samplers.back().angleRange();
        low = std::min(low, min);
        high = std::max(high, max);
    }
    const std::size_t last = poses.front().size() - 1;
    JointAnimation out{{static_cast<float>(std::max<std::size_t>(last, 1)), loops}, {}};
    const float step = std::ldexp(1.0F, static_cast<int>(angleShift(low, high)));
    for (const JointSampler& sampler : samplers) {
        out.joints.push_back(sampler.tracks(step, tolerance));
    }
    return out;
}

}  // namespace

std::vector<std::string> motionNames(const std::filesystem::path& path) {
    const importer::GltfFile file(path);
    std::vector<std::string> out;
    for (const importer::Json& animation : importer::list(file.root(), "animations")) {
        out.push_back(animation.value("name", ""));
    }
    return out;
}

JointAnimation readMotion(const std::filesystem::path& path, const Skeleton& skeleton, bool loops,
                          const std::string& name) {
    const Motion motion = Motion::read(path, name);
    const auto last = static_cast<std::size_t>(std::lround(motion.seconds * kFramesPerSecond));
    if (last >= kMaxFrames) {
        fail("{} is too long", path.filename().string());
    }
    std::vector<float> times;
    for (std::size_t frame = 0; frame <= last; ++frame) {
        times.push_back(static_cast<float>(frame) / kFramesPerSecond);
    }
    const Matches matches = matchJoints(motion, skeleton);
    if (sameSkeleton(matches, skeleton)) {
        return toAnimation(copyJoints(matches, skeleton, times), skeleton, loops, kExact);
    }
    try {
        return toAnimation(retarget(motion, skeleton, times), skeleton, loops, kClose);
    } catch (const Error& problem) {
        fail("{} cannot be fitted to this model: {}", path.filename().string(), problem.what());
    }
}

}  // namespace stagekit
