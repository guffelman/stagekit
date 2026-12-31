#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "import/quaternion.hpp"
#include "stagekit/import/gltf_file.hpp"

namespace stagekit::importer {

struct Channel {
    std::vector<float> times;
    std::vector<Vec4> values;
    bool stepped = false;

    [[nodiscard]] Vec4 at(float time, bool rotation) const;
};

struct NodePose {
    Vec3 position;
    Quaternion rotation;
    Vec3 scale{1, 1, 1};

    [[nodiscard]] Matrix matrix() const;
};

struct MotionNode {
    std::string name;
    std::optional<std::size_t> parent;
    NodePose rest;
    std::optional<Channel> position;
    std::optional<Channel> rotation;
    std::optional<Channel> scale;
    bool joint = false;

    [[nodiscard]] bool isAnimated() const { return position || rotation || scale; }
    [[nodiscard]] NodePose at(float time) const;
};

[[nodiscard]] std::vector<MotionNode> readMotionNodes(const GltfFile& file);
[[nodiscard]] std::vector<std::size_t> parentsFirst(const std::vector<MotionNode>& nodes);

struct Motion {
    std::vector<MotionNode> nodes;
    std::vector<std::size_t> order;
    float seconds = 0;

    [[nodiscard]] static Motion read(const std::filesystem::path& path, const std::string& name);
    [[nodiscard]] std::size_t lastFrame(const std::filesystem::path& path) const;
};

}  // namespace stagekit::importer
