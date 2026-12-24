#pragma once

#include <filesystem>

#include "stagekit/formats/sound.hpp"

namespace stagekit {

[[nodiscard]] Sound readSound(const std::filesystem::path& file);

}  // namespace stagekit
