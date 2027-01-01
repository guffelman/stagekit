#include "stagekit/import/creature.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <format>
#include <nlohmann/json.hpp>
#include <ranges>

#include "formats/model_blocks.hpp"
#include "import/angles.hpp"
#include "import/character_file.hpp"
#include "import/gltf_motion.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/material_effect.hpp"
#include "stagekit/import/blender.hpp"
#include "stagekit/import/gltf_nodes.hpp"
#include "stagekit/import/motion.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit {
namespace {

using importer::MotionNode;
using importer::NodePose;
using nlohmann::json;

constexpr std::string_view kRoot = "creature";
constexpr const char* kStill = "rest";
constexpr std::size_t kPoseSize = 10;
constexpr unsigned kFarthest = 9;
constexpr std::string_view kTrail = "trail.";
constexpr std::string_view kNewest = ".0";

struct Bones {
    std::vector<std::size_t> nodes;
    std::vector<float> rest;
    Skeleton skeleton;
};

JointPose toJointPose(const NodePose& pose) {
    JointPose out;
    out.scale = pose.scale;
    out.position = pose.position * kUnitsPerMeter;
    std::ranges::transform(importer::toAngles(pose.rotation), out.angle.begin(), [](float angle) {
        return static_cast<std::int16_t>(static_cast<std::int32_t>(std::lround(angle)));
    });
    return out;
}

void addPose(const NodePose& pose, std::vector<float>& out) {
    const auto& [x, y, z, w] = pose.rotation;
    const Vec3 at = pose.position * kUnitsPerMeter;
    for (const double turn : {x, y, z, w}) {
        out.push_back(static_cast<float>(turn));
    }
    out.insert(out.end(), {at.x, at.y, at.z, pose.scale.x, pose.scale.y, pose.scale.z});
}

std::vector<bool> carriesJoints(const std::vector<MotionNode>& nodes) {
    std::vector<bool> out(nodes.size());
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        std::optional<std::size_t> at = nodes[index].joint ? std::optional(index) : std::nullopt;
        while (at && !out[*at]) {
            out[*at] = true;
            at = nodes[*at].parent;
        }
    }
    return out;
}

Bones readBones(const std::filesystem::path& path) {
    const std::vector<MotionNode> nodes = importer::readMotionNodes(importer::GltfFile(path));
    const std::vector<bool> used = carriesJoints(nodes);
    Bones out{{}, {}, model::singleJoint({})};
    std::vector<Joint>& joints = out.skeleton.joints;
    joints.front().name = kRoot;
    std::vector<std::size_t> places(nodes.size());
    for (const std::size_t index : importer::parentsFirst(nodes)) {
        if (!used[index]) {
            continue;
        }
        const MotionNode& node = nodes[index];
        Joint joint = joints.front();
        joint.name = node.name;
        joint.parent = node.parent ? places[*node.parent] : 0;
        joint.rest = toJointPose(node.rest);
        places[index] = joints.size();
        out.skeleton.order.push_back(joints.size());
        out.nodes.push_back(index);
        addPose(node.rest, out.rest);
        joints.push_back(std::move(joint));
    }
    return out;
}

std::vector<float> readPoses(const std::filesystem::path& path, const Bones& bones,
                             const std::string& name) {
    const auto motion = importer::Motion::read(path, name);
    const std::size_t last = motion.lastFrame(path);
    std::vector<float> out;
    for (std::size_t frame = 0; frame <= last; ++frame) {
        for (const std::size_t node : bones.nodes) {
            addPose(motion.nodes[node].at(static_cast<float>(frame) / kFramesPerSecond), out);
        }
    }
    return out;
}

unsigned lastLevel(const Model& model, const Mesh& mesh, const std::string& material) {
    const auto isFarther = [&](const Mesh& other) {
        return other.farLevel > mesh.farLevel && model.materials[other.material].name == material;
    };
    unsigned out = kFarthest;
    for (const Mesh& other : model.meshes | std::views::filter(isFarther)) {
        out = std::min(out, other.farLevel - 1U);
    }
    return out;
}

bool isNewestRib(const std::string& name) {
    return name.starts_with(kTrail) && name.ends_with(kNewest);
}

json toJson(const CreatureEdges& edges) {
    json out = json::object();
    for (const auto& [joint, edge] : edges) {
        json& points = out[std::to_string(joint)];
        for (const Vec3& at : edge) {
            points.push_back({at.x, at.y, at.z});
        }
    }
    return out;
}

}  // namespace

std::string plainName(std::string name) {
    std::ranges::transform(name, name.begin(), [](unsigned char letter) {
        return std::isalnum(letter) != 0 ? static_cast<char>(std::tolower(letter)) : '_';
    });
    return name;
}

Creature Creature::read(const std::filesystem::path& path) {
    if (lowerExtension(path) == ".blend") {
        const TemporaryFolder work;
        const std::filesystem::path exported = work.path() / "creature.glb";
        exportCreature(path, exported);
        return read(exported);
    }
    const Bones bones = readBones(path);
    Model empty;
    empty.skeleton = bones.skeleton;
    Creature out{
        importer::readSkinned(path, empty), {}, {}, importer::readNotes(importer::GltfFile(path))};
    for (const std::string& name : motionNames(path)) {
        out.motions[plainName(name)] = readPoses(path, bones, name);
    }
    for (const std::string& name : cyclicMotions(path)) {
        out.cyclic.insert(plainName(name));
    }
    if (out.motions.empty()) {
        out.motions[kStill] = bones.rest;
    }
    return out;
}

Bytes Creature::archive() const {
    Archive out;
    const std::vector<Model> parts = model.splitSkinned();
    for (std::size_t part = 0; part < parts.size(); ++part) {
        const std::string name = part == 0 ? "model.bmd" : std::format("model{}.bmd", part);
        out.add("bmdr", name, parts[part].writeSkinned());
    }
    return out.write();
}

CreatureEdges Creature::edges() const {
    const Skeleton& bones = model.skeleton;
    CreatureEdges out;
    for (const Mesh& mesh : model.meshes) {
        for (std::size_t corner = 0; corner < mesh.matrixIndices.size(); ++corner) {
            const std::size_t rib =
                bones.drawList.at(mesh.matrixIndices[corner]).weights.front().joint;
            if (!isNewestRib(bones.joints[rib].name)) {
                continue;
            }
            const Vec3 at = bones.inverseBinds.at(rib).point(mesh.vertices[corner].position);
            std::vector<Vec3>& edge = out[bones.joints[rib].parent.value_or(0)];
            if (std::ranges::find(edge, at) == edge.end()) {
                edge.push_back(at);
            }
        }
    }
    return out;
}

std::size_t Creature::framesOf(const std::vector<float>& motion) const {
    return motion.size() / (kPoseSize * (model.skeleton.joints.size() - 1));
}

std::vector<Matrix> Creature::jointsAt(const std::vector<float>& motion, std::size_t frame) const {
    const std::vector<Joint>& joints = model.skeleton.joints;
    std::vector<Matrix> out(joints.size());
    const float* pose = &motion.at(frame * kPoseSize * (joints.size() - 1));
    for (std::size_t joint = 1; joint < joints.size(); ++joint, pose += kPoseSize) {
        const NodePose held{{pose[4], pose[5], pose[6]},
                            {pose[0], pose[1], pose[2], pose[3]},
                            {pose[7], pose[8], pose[9]}};
        out[joint] = out[joints[joint].parent.value_or(0)] * held.matrix();
    }
    return out;
}

Bytes Creature::poses() const {
    const Bounds bounds = model.bounds();
    const Vec3 size = bounds.high - bounds.low;
    json about{{"radius", std::min(size.x, size.z) / 2},
               {"height", bounds.high.y},
               {"joints", json::array()},
               {"motions", json::object()},
               {"edges", toJson(edges())},
               {"farLevels", json::array()},
               {"effects", json::array()}};
    const std::vector<Model> parts = model.splitSkinned();
    about["parts"] = parts.size();
    for (const Model& part : parts) {
        for (const Mesh& mesh : part.meshes) {
            const std::string& material = part.materials[mesh.material].name;
            about["farLevels"].push_back({mesh.farLevel, lastLevel(model, mesh, material)});
            about["effects"].push_back(effectName(material));
        }
    }
    for (const Joint& joint : model.skeleton.joints | std::views::drop(1)) {
        about["joints"].push_back({{"name", joint.name}, {"parent", joint.parent.value_or(0)}});
    }
    std::size_t start = 0;
    for (const auto& [name, values] : motions) {
        about["motions"][name] = {{"start", start}, {"frames", framesOf(values)}};
        if (cyclic.contains(name)) {
            about["motions"][name]["loops"] = true;
        }
        start += values.size();
    }
    const std::string text = about.dump() + "\n";
    Bytes out(text.begin(), text.end());
    for (const std::vector<float>& values : std::views::values(motions)) {
        for (const float value : values) {
            const auto bits = std::bit_cast<std::uint32_t>(value);
            for (int shift = 0; shift < 32; shift += 8) {
                out.push_back(static_cast<std::uint8_t>(bits >> shift));
            }
        }
    }
    return out;
}

}  // namespace stagekit
