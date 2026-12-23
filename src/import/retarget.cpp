#include "import/retarget.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

#include "import/body.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::importer {
namespace {

struct GlobalPose {
    std::vector<Quaternion> rotations;
    std::vector<Vec3> positions;
};

struct Link {
    std::size_t source = 0;
    Quaternion align;
};

Rig toRig(const Motion& motion) {
    Rig out;
    for (const MotionNode& node : motion.nodes) {
        out.push_back({node.name, node.parent, node.joint});
    }
    return out;
}

Rig toRig(const Skeleton& skeleton) {
    Rig out;
    for (const Joint& joint : skeleton.joints) {
        out.push_back({joint.name, joint.parent, true});
    }
    return out;
}

template <typename Pose>
GlobalPose globalPose(const Motion& motion, const Pose& localPose) {
    GlobalPose out{std::vector<Quaternion>(motion.nodes.size()),
                   std::vector<Vec3>(motion.nodes.size())};
    std::vector<Matrix> matrices(motion.nodes.size());
    for (const std::size_t index : motion.order) {
        const NodePose pose = localPose(motion.nodes[index]);
        const auto parent = motion.nodes[index].parent;
        matrices[index] = parent ? matrices[*parent] * pose.matrix() : pose.matrix();
        out.rotations[index] = parent ? out.rotations[*parent] * pose.rotation : pose.rotation;
        out.positions[index] = matrices[index].point({});
    }
    return out;
}

GlobalPose globalPose(const Skeleton& skeleton) {
    GlobalPose out{std::vector<Quaternion>(skeleton.joints.size()), {}};
    for (const std::size_t index : skeleton.order) {
        const Joint& joint = skeleton.joints[index];
        const Quaternion local = toQuaternion(joint.rest.angle);
        out.rotations[index] = joint.parent ? out.rotations[*joint.parent] * local : local;
    }
    for (const Matrix& matrix : skeleton.jointMatrices(skeleton.rest())) {
        out.positions.push_back(matrix.point({}));
    }
    return out;
}

Vec3 nearestAxis(const Vec3& v) {
    const Vec3 size{std::abs(v.x), std::abs(v.y), std::abs(v.z)};
    if (size.x >= size.y && size.x >= size.z) {
        return {std::copysign(1.0F, v.x), 0, 0};
    }
    if (size.y >= size.z) {
        return {0, std::copysign(1.0F, v.y), 0};
    }
    return {0, 0, std::copysign(1.0F, v.z)};
}

Vec3 midpoint(const std::array<Limb, 2>& limbs, const GlobalPose& pose) {
    return (pose.positions[limbs[0].upper] + pose.positions[limbs[1].upper]) * 0.5F;
}

Quaternion facing(const Body& body, const GlobalPose& rest) {
    const Vec3 left =
        nearestAxis(rest.positions[body.legs[0].upper] - rest.positions[body.legs[1].upper]);
    const Vec3 up = nearestAxis(midpoint(body.arms, rest) - midpoint(body.legs, rest));
    const Vec3 front = cross(left, up);
    if (length(front) == 0) {
        fail("the body does not stand upright at rest");
    }
    return toQuaternion(left, up, front);
}

float legLength(const Body& body, const GlobalPose& rest) {
    const Limb& leg = body.legs[0];
    return length(rest.positions[leg.upper] - rest.positions[leg.lower]) +
           length(rest.positions[leg.lower] - rest.positions[leg.end]);
}

class Retargeter {
public:
    Retargeter(const Motion& motion, const Skeleton& skeleton)
        : motion_(motion),
          skeleton_(skeleton),
          from_(Body::find(toRig(motion))),
          to_(Body::find(toRig(skeleton))),
          fromRest_(globalPose(motion, [](const MotionNode& node) { return node.rest; })),
          toRest_(globalPose(skeleton)),
          align_(facing(to_, toRest_) * facing(from_, fromRest_).inverse()) {
        if ((facing(to_, toRest_) * Vec3{0, 1, 0}).y < 0.5F) {
            fail("this model does not stand on two legs");
        }
        linkBody();
        scale_ = legLength(to_, toRest_) / legLength(from_, fromRest_);
        if (!std::isfinite(scale_) || scale_ <= 0) {
            fail("the legs in the file have no length");
        }
    }

    [[nodiscard]] NodePoses poses(std::span<const float> times) const {
        std::vector<GlobalPose> frames;
        for (const float time : times) {
            frames.push_back(
                globalPose(motion_, [&](const MotionNode& node) { return node.at(time); }));
        }
        const std::vector<Vec3> hips = hipPath(frames);
        NodePoses out(skeleton_.joints.size());
        for (std::size_t frame = 0; frame < frames.size(); ++frame) {
            addFrame(frames[frame], hips[frame], out);
        }
        return out;
    }

private:
    void link(std::size_t target, std::size_t source, const Quaternion& align = {}) {
        links_.try_emplace(target, Link{source, align});
    }

    void linkLimb(const Limb& target, const Limb& source, bool alignEnd) {
        const auto align = [&](std::size_t start, std::size_t end, std::size_t sourceStart,
                               std::size_t sourceEnd) {
            return rotationBetween(
                toRest_.positions[end] - toRest_.positions[start],
                align_ * (fromRest_.positions[sourceEnd] - fromRest_.positions[sourceStart]));
        };
        const Quaternion upper = align(target.upper, target.lower, source.upper, source.lower);
        const Quaternion lower = align(target.lower, target.end, source.lower, source.end);
        if (target.root && source.root) {
            link(*target.root, *source.root);
        }
        link(target.upper, source.upper, upper);
        link(target.lower, source.lower, lower);
        link(target.end, source.end, alignEnd ? lower : Quaternion{});
    }

    void linkSpine() {
        const std::size_t count = to_.spine.size();
        for (std::size_t at = 0; at < count; ++at) {
            const std::size_t nearest = ((at + 1) * from_.spine.size() + count / 2) / count;
            link(to_.spine[at], from_.spine[std::max<std::size_t>(nearest, 1) - 1]);
        }
    }

    void linkBody() {
        link(to_.hips, from_.hips);
        link(to_.pelvis, from_.pelvis);
        if (!from_.spine.empty()) {
            linkSpine();
        }
        if (to_.neck && from_.neck) {
            link(*to_.neck, *from_.neck);
        }
        if (to_.head && from_.head) {
            link(*to_.head, *from_.head);
        }
        for (std::size_t side = 0; side < to_.arms.size(); ++side) {
            linkLimb(to_.arms[side], from_.arms[side], true);
            linkLimb(to_.legs[side], from_.legs[side], false);
        }
    }

    [[nodiscard]] std::vector<Vec3> hipPath(const std::vector<GlobalPose>& frames) const {
        std::vector<Vec3> out;
        float ground = std::numeric_limits<float>::max();
        for (const GlobalPose& pose : frames) {
            out.push_back(align_ * midpoint(from_.legs, pose) * scale_);
            for (const Limb& leg : from_.legs) {
                ground = std::min(ground, (align_ * pose.positions[leg.end]).y * scale_);
            }
        }
        const Vec3 rest = midpoint(to_.legs, toRest_);
        const Vec3 start = out.front();
        const Vec3 travel = out.back() - start;
        const float ankle =
            std::min(toRest_.positions[to_.legs[0].end].y, toRest_.positions[to_.legs[1].end].y);
        const auto last = static_cast<float>(std::max<std::size_t>(out.size() - 1, 1));
        for (std::size_t frame = 0; frame < out.size(); ++frame) {
            const Vec3 sway = out[frame] - start - travel * (static_cast<float>(frame) / last);
            out[frame] = {rest.x + sway.x, out[frame].y - ground + ankle, rest.z + sway.z};
        }
        return out;
    }

    [[nodiscard]] Quaternion rotationFromRest(const GlobalPose& pose, std::size_t source) const {
        return align_ * pose.rotations[source] * fromRest_.rotations[source].inverse() *
               align_.inverse();
    }

    void addFrame(const GlobalPose& source, const Vec3& hips, NodePoses& out) const {
        std::vector<Quaternion> rotations(skeleton_.joints.size());
        std::vector<Matrix> matrices(skeleton_.joints.size());
        for (const std::size_t index : skeleton_.order) {
            const Joint& joint = skeleton_.joints[index];
            const Quaternion parentRotation =
                joint.parent ? rotations[*joint.parent] : Quaternion{};
            const Matrix parent = joint.parent ? matrices[*joint.parent] : Matrix();
            NodePose pose{joint.rest.position, toQuaternion(joint.rest.angle), joint.rest.scale};
            if (const auto found = links_.find(index); found != links_.end()) {
                const Link& link = found->second;
                pose.rotation = (parentRotation.inverse() * rotationFromRest(source, link.source) *
                                 link.align * toRest_.rotations[index])
                                    .normalized();
            }
            if (index == to_.hips) {
                const Vec3 offset = toRest_.positions[to_.hips] - midpoint(to_.legs, toRest_);
                pose.position =
                    parent.inverse().point(hips + rotationFromRest(source, from_.hips) * offset);
            }
            rotations[index] = parentRotation * pose.rotation;
            matrices[index] = parent * pose.matrix();
            out[index].push_back(pose);
        }
    }

    const Motion& motion_;
    const Skeleton& skeleton_;
    Body from_;
    Body to_;
    GlobalPose fromRest_;
    GlobalPose toRest_;
    Quaternion align_;
    std::map<std::size_t, Link> links_;
    float scale_ = 1;
};

}  // namespace

NodePoses retarget(const Motion& motion, const Skeleton& skeleton, std::span<const float> times) {
    return Retargeter(motion, skeleton).poses(times);
}

}  // namespace stagekit::importer
