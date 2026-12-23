#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace stagekit::importer {

struct RigNode {
    std::string name;
    std::optional<std::size_t> parent;
    bool usable = true;
};

using Rig = std::vector<RigNode>;

struct Limb {
    std::optional<std::size_t> root;
    std::size_t upper = 0;
    std::size_t lower = 0;
    std::size_t end = 0;
};

struct Body {
    std::size_t hips = 0;
    std::size_t pelvis = 0;
    std::vector<std::size_t> spine;
    std::optional<std::size_t> neck;
    std::optional<std::size_t> head;
    std::array<Limb, 2> arms;
    std::array<Limb, 2> legs;

    [[nodiscard]] static Body find(const Rig& rig);
};

}  // namespace stagekit::importer
