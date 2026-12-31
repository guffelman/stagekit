#pragma once

#include <filesystem>

namespace stagekit::courage {

void requireNoLinkTo(const std::filesystem::path& root, const std::filesystem::path& path);
void requireInside(const std::filesystem::path& root, const std::filesystem::path& folder);

}  // namespace stagekit::courage
