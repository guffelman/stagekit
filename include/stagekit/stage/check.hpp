#pragma once

#include <filesystem>

namespace stagekit {

struct ModReport {
    std::filesystem::path stage;
    std::size_t rooms = 0;
    std::size_t triangles = 0;
};

[[nodiscard]] ModReport checkMod(const std::filesystem::path& folder);

}  // namespace stagekit
