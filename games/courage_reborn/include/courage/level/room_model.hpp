#pragma once

#include <filesystem>

#include "courage/import/scene.hpp"
#include "courage/level/scene.hpp"

namespace stagekit::level {

[[nodiscard]] stagekit::Scene roomScene(const std::filesystem::path& looks, const Object& room);

}  // namespace stagekit::level
