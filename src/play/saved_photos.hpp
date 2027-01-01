#pragma once

#include <filesystem>
#include <string>

namespace stagekit::play {

[[nodiscard]] std::string compareWithSaved(const std::filesystem::path& photo,
                                           const std::filesystem::path& saved);

}  // namespace stagekit::play
