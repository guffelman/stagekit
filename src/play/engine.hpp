#pragma once

#include <filesystem>

namespace stagekit::play {

[[nodiscard]] std::filesystem::path buildEngine(unsigned jobs);

}  // namespace stagekit::play
