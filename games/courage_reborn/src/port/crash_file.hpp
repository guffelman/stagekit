#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "stagekit/framework/crash.hpp"

namespace stagekit::courage {

[[nodiscard]] std::optional<Crash> findCrash(const std::filesystem::path& data,
                                             std::filesystem::file_time_type since);

[[nodiscard]] std::string explainCrash(const Crash& crash, const Doing& doing);

}  // namespace stagekit::courage
