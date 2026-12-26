#pragma once

#include <nlohmann/json_fwd.hpp>

#include "stagekit/formats/layout.hpp"

namespace stagekit::level {

[[nodiscard]] nlohmann::json exitToJson(const ExitRecord& exit);
[[nodiscard]] ExitRecord readExit(const nlohmann::json& in);

}  // namespace stagekit::level
