#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "stagekit/level/land.hpp"
#include "stagekit/level/scene.hpp"

namespace stagekit::level {

inline constexpr std::string_view kLandExtension = ".land";
inline constexpr std::string_view kPaintsFile = "models/paints.glb";

[[nodiscard]] Land readLand(const std::filesystem::path& file);
void writeLand(const std::filesystem::path& file, const Land& land);
[[nodiscard]] std::string freeLandFile(const Scene& scene, const std::vector<Object>& added);

}  // namespace stagekit::level
