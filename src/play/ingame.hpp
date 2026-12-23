#pragma once

#include <filesystem>

namespace stagekit::play {

struct TestOptions {
    std::filesystem::path disc;
    std::filesystem::path shotFolder;
    int timeout = 180;
    int hour = 12;
};

void testInGame(const std::filesystem::path& mod, const TestOptions& options);

}  // namespace stagekit::play
