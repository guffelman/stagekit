#pragma once

#include <filesystem>

namespace stagekit::play {

void captureWindow(long process, const std::filesystem::path& target);

}  // namespace stagekit::play
