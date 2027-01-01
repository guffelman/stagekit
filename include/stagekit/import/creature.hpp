#pragma once

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "stagekit/formats/model.hpp"

namespace stagekit {

using CreatureEdges = std::map<std::size_t, std::vector<Vec3>>;

[[nodiscard]] std::string plainName(std::string name);

struct Creature {
    Model model;
    std::map<std::string, std::vector<float>> motions;
    std::set<std::string> cyclic;
    std::vector<std::string> notes;

    [[nodiscard]] static Creature read(const std::filesystem::path& path);
    [[nodiscard]] Bytes archive() const;
    [[nodiscard]] Bytes poses() const;
    [[nodiscard]] CreatureEdges edges() const;
    [[nodiscard]] std::size_t framesOf(const std::vector<float>& motion) const;
    [[nodiscard]] std::vector<Matrix> jointsAt(const std::vector<float>& motion,
                                               std::size_t frame) const;
};

}  // namespace stagekit
