#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "stagekit/formats/model.hpp"

namespace stagekit {

struct Creature {
    Model model;
    std::map<std::string, std::vector<float>> motions;

    [[nodiscard]] static Creature read(const std::filesystem::path& path);
    [[nodiscard]] Bytes archive() const;
    [[nodiscard]] Bytes poses() const;
};

}  // namespace stagekit
