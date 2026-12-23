#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "stagekit/preview/views.hpp"

namespace stagekit::preview {

struct PhotoPlan {
    std::string stage;
    unsigned room = 0;
    unsigned spawn = 0;
    std::vector<Vec3> route;
    std::vector<View> views;

    [[nodiscard]] static PhotoPlan of(const Stage& stage, std::vector<View> views,
                                      std::vector<Vec3> route = {});
    [[nodiscard]] static PhotoPlan read(const std::filesystem::path& path);
    void write(const std::filesystem::path& path) const;
};

}  // namespace stagekit::preview
