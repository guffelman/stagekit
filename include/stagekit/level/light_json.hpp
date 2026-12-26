#pragma once

#include <filesystem>
#include <nlohmann/json_fwd.hpp>

#include "stagekit/level/stage_light.hpp"

namespace stagekit::level {

[[nodiscard]] nlohmann::json lightToJson(const StageLight& light);
[[nodiscard]] nlohmann::json lampToJson(const LampLook& lamp);
[[nodiscard]] LampLook readLamp(const nlohmann::json& in);
[[nodiscard]] nlohmann::json flameToJson(const FlameLook& flame);
[[nodiscard]] FlameLook readFlame(const nlohmann::json& in);
[[nodiscard]] StageLight readFirstLight(const std::filesystem::path& file);
[[nodiscard]] StageLight readLight(const nlohmann::json& in);

}  // namespace stagekit::level
