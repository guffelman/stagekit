#pragma once

#include <filesystem>
#include <vector>

namespace stagekit::play {

struct TestOptions {
    std::filesystem::path disc;
    std::filesystem::path shotFolder;
    int timeout = 180;
    int hour = 12;
};

void testInGame(const std::vector<std::filesystem::path>& mods, const TestOptions& options);

}  // namespace stagekit::play
