#pragma once

#include <filesystem>

#include "stagekit/import/scene.hpp"
#include "stagekit/level/scene.hpp"

namespace stagekit::level {

[[nodiscard]] stagekit::Scene roomScene(const std::filesystem::path& looks, const Object& room);

}  // namespace stagekit::level
