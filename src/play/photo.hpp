#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "stagekit/preview/photo_plan.hpp"

namespace stagekit::play {

struct PhotoOptions {
    std::filesystem::path disc;
    std::filesystem::path mod;
    std::filesystem::path shotFolder;
};

void takePhotos(const preview::PhotoPlan& plan, const PhotoOptions& options);
void walkRoute(const preview::PhotoPlan& plan, const PhotoOptions& options);

}  // namespace stagekit::play
