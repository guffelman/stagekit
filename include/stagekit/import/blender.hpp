#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/export/character.hpp"

namespace stagekit {

[[nodiscard]] std::string blenderProgram();
void stopBlender();
[[nodiscard]] std::vector<std::string> liveBlender(const std::filesystem::path& blend,
                                                   std::string_view surfaces);
[[nodiscard]] std::filesystem::path newestVersion(const std::filesystem::path& file);
void exportBlend(const std::filesystem::path& blend, const std::filesystem::path& target);
void exportCharacter(const std::filesystem::path& blend, const std::filesystem::path& target);
void exportCreature(const std::filesystem::path& blend, const std::filesystem::path& target);
void exportMotion(const std::filesystem::path& blend, const std::filesystem::path& target);
void importMotion(const std::filesystem::path& source, const std::filesystem::path& target);
void convertToBlend(const std::filesystem::path& source, const std::filesystem::path& target);
void convertToBlend(std::span<const PlacedModel> models, const std::filesystem::path& target);
void packBlend(const std::filesystem::path& source, const std::filesystem::path& target);
void showAround(const std::filesystem::path& blend, std::span<const PlacedModel> models);
void makeBlend(const std::filesystem::path& target, const Character& character,
               std::span<const Clip> clips);

}  // namespace stagekit
