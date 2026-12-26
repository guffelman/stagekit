#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "stagekit/formats/animation.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit {

struct Clip {
    std::string name;
    JointAnimation motion;
};

struct Attachment {
    Model model;
    std::optional<std::size_t> joint;
};

struct Character {
    Model body;
    std::vector<Attachment> attachments;
};

struct PlacedModel {
    Model model;
    Matrix place;
};

void writeModels(const std::filesystem::path& file, std::span<const PlacedModel> models);
void writeCharacter(const std::filesystem::path& file, const Character& character,
                    std::span<const Clip> clips);

}  // namespace stagekit
