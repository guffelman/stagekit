#pragma once

#include <filesystem>
#include <string>

#include "stagekit/game/game_options.hpp"

namespace stagekit::courage {

[[nodiscard]] GameOptions readModOptions(const std::filesystem::path& data,
                                         const std::filesystem::path& folder);
void setModOption(const std::filesystem::path& data, const std::filesystem::path& folder,
                  const std::string& id, const OptionValue& value);
void resetModOptions(const std::filesystem::path& data, const std::filesystem::path& folder);

}  // namespace stagekit::courage
