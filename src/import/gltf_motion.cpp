#include "import/gltf_motion.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>

#include "stagekit/formats/animation.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::importer {
namespace {

constexpr float kMaxFrames = 32767;

Quaternion toQuaternion(const Vec4& v) { return Quaternion{v[0], v[1], v[2], v[3]}.normalized(); }

Vec4 readVec4(const Json& node, const char* name, Vec4 out) {
    const Json& values = list(node, name);
    for (std::size_t index = 0; index < std::min(values.size(), out.size()); ++index) {
        out[index] = values[index].get<float>();
    }
    return out;
}

NodePose readRest(const Json& node) {
    if (!node.contains("matrix")) {
        return {toVec3(readVec4(node, "translation", {})),
                toQuaternion(readVec4(node, "rotation", {0, 0, 0, 1})),
                toVec3(readVec4(node, "scale", {1, 1, 1, 0}))};
    }
    const auto cells = node["matrix"].get<std::array<float, 16>>();
    const auto column = [&](std::size_t at) {
        return Vec3{cells[at * 4], cells[at * 4 + 1], cells[at * 4 + 2]};
    };
    const Vec3 x = column(0);
    const Vec3 y = column(1);
    const Vec3 z = column(2);
    return {column(3),
            importer::toQuaternion(normalized(x), normalized(y), normalized(z)),
            {length(x), length(y), length(z)}};
}

std::vector<Vec4> dropTangents(const std::vector<Vec4>& values) {
    std::vector<Vec4> out;
    for (std::size_t at = 1; at < values.size(); at += 3) {
        out.push_back(values[at]);
    }
    return out;
}

Channel readChannel(const GltfFile& file, const Json& sampler) {
    Channel out;
    for (const Vec4& time : file.vectors(sampler.at("input").get<std::size_t>())) {
        out.times.push_back(time[0]);
    }
    out.values = file.vectors(sampler.at("output").get<std::size_t>());
    const std::string interpolation = sampler.value("interpolation", "LINEAR");
    if (interpolation == "CUBICSPLINE") {
        out.values = dropTangents(out.values);
    }
    if (out.times.empty() || out.values.size() != out.times.size() ||
        !std::ranges::is_sorted(out.times)) {
        fail("the animation has a channel with broken times");
    }
    out.stepped = interpolation == "STEP";
    return out;
}

void markJoints(const GltfFile& file, std::vector<MotionNode>& nodes) {
    const Json& skins = list(file.root(), "skins");
    if (skins.empty()) {
        for (MotionNode& node : nodes) {
            node.joint = true;
        }
        return;
    }
    for (const Json& skin : skins) {
        for (const Json& joint : skin.at("joints")) {
            nodes.at(joint.get<std::size_t>()).joint = true;
        }
    }
    std::vector<std::size_t> tips;
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const auto parent = nodes[index].parent;
        if (parent && nodes[*parent].joint && !file.item("nodes", index).contains("mesh")) {
            tips.push_back(index);
        }
    }
    for (const std::size_t tip : tips) {
        nodes[tip].joint = true;
    }
}

const Json& findAnimation(const GltfFile& file, const std::filesystem::path& path,
                          const std::string& name) {
    const Json& animations = list(file.root(), "animations");
    if (animations.empty()) {
        fail("{} has no animation in it", path.filename().string());
    }
    if (name.empty()) {
        return animations[0];
    }
    for (const Json& animation : animations) {
        if (animation.value("name", "") == name) {
            return animation;
        }
    }
    fail("{} has no animation called {}", path.filename().string(), name);
}

std::optional<Channel>* findChannel(MotionNode& node, std::string_view path) {
    if (path == "translation") {
        return &node.position;
    }
    if (path == "rotation") {
        return &node.rotation;
    }
    return path == "scale" ? &node.scale : nullptr;
}

}  // namespace

Vec4 Channel::at(float time, bool rotation) const {
    const auto after = std::ranges::upper_bound(times, time);
    if (after == times.begin()) {
        return values.front();
    }
    const auto index = static_cast<std::size_t>(after - times.begin()) - 1;
    if (after == times.end() || stepped) {
        return values[index];
    }
    const float t = (time - times[index]) / (times[index + 1] - times[index]);
    const Vec4& a = values[index];
    const Vec4& b = values[index + 1];
    const float cosine = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    const float sign = rotation && cosine < 0 ? -1.0F : 1.0F;
    Vec4 out{};
    for (std::size_t part = 0; part < out.size(); ++part) {
        out[part] = a[part] + (b[part] * sign - a[part]) * t;
    }
    return out;
}

Matrix NodePose::matrix() const {
    const Vec3 x = rotation * Vec3{scale.x, 0, 0};
    const Vec3 y = rotation * Vec3{0, scale.y, 0};
    const Vec3 z = rotation * Vec3{0, 0, scale.z};
    return Matrix(x, y, z, position);
}

NodePose MotionNode::at(float time) const {
    return {position ? toVec3(position->at(time, false)) : rest.position,
            rotation ? toQuaternion(rotation->at(time, true)) : rest.rotation,
            scale ? toVec3(scale->at(time, false)) : rest.scale};
}

std::vector<MotionNode> readMotionNodes(const GltfFile& file) {
    const Json& nodes = list(file.root(), "nodes");
    std::vector<MotionNode> out;
    for (const Json& node : nodes) {
        out.push_back({node.value("name", ""), std::nullopt, readRest(node), {}, {}, {}, false});
    }
    for (std::size_t parent = 0; parent < nodes.size(); ++parent) {
        for (const Json& child : list(nodes[parent], "children")) {
            out.at(child.get<std::size_t>()).parent = parent;
        }
    }
    markJoints(file, out);
    return out;
}

std::vector<std::size_t> parentsFirst(const std::vector<MotionNode>& nodes) {
    std::vector<std::size_t> out;
    std::vector<bool> done(nodes.size());
    while (out.size() < nodes.size()) {
        const std::size_t before = out.size();
        for (std::size_t index = 0; index < nodes.size(); ++index) {
            const auto parent = nodes[index].parent;
            if (!done[index] && (!parent || done[*parent])) {
                done[index] = true;
                out.push_back(index);
            }
        }
        if (out.size() == before) {
            fail("the file has a bone that is its own parent");
        }
    }
    return out;
}

Motion Motion::read(const std::filesystem::path& path, const std::string& name) {
    const GltfFile file(path);
    const Json& animation = findAnimation(file, path, name);
    Motion out{readMotionNodes(file), {}, 0};
    out.order = parentsFirst(out.nodes);
    for (const Json& entry : animation.at("channels")) {
        const Json& target = entry.at("target");
        if (!target.contains("node")) {
            continue;
        }
        MotionNode& node = out.nodes.at(target["node"].get<std::size_t>());
        if (std::optional<Channel>* channel =
                findChannel(node, target.at("path").get<std::string>())) {
            *channel = readChannel(
                file, animation.at("samplers").at(entry.at("sampler").get<std::size_t>()));
            out.seconds = std::max(out.seconds, (*channel)->times.back());
        }
    }
    return out;
}

std::size_t Motion::lastFrame(const std::filesystem::path& path) const {
    const float last = std::round(seconds * kFramesPerSecond);
    if (!(last < kMaxFrames)) {
        fail("{} is too long", path.filename().string());
    }
    return static_cast<std::size_t>(last);
}

}  // namespace stagekit::importer
