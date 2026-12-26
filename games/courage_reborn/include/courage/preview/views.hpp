#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "courage/stage/stage.hpp"
#include "stagekit/preview/renderer.hpp"

namespace stagekit::preview {

struct View {
    std::string name;
    unsigned room = 0;
    Camera camera;
    float hour = 12;
};

void writePreviews(const Stage& stage, const std::filesystem::path& folder,
                   const std::vector<View>& views = {});

}  // namespace stagekit::preview
