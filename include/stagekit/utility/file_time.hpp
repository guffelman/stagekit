#pragma once

#include <filesystem>
#include <optional>

#include "stagekit/import/blender.hpp"

namespace stagekit {

using FileTime = std::optional<std::filesystem::file_time_type>;

[[nodiscard]] inline FileTime fileTime(const std::filesystem::path& file) {
    std::error_code missing;
    const auto time = std::filesystem::last_write_time(newestVersion(file), missing);
    if (missing) {
        return std::nullopt;
    }
    return time;
}

}  // namespace stagekit
