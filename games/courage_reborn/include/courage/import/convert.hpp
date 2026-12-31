#pragma once

#include <filesystem>
#include <string_view>

#include "stagekit/formats/image.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit {

[[nodiscard]] Model gameModel(const std::filesystem::path& file, float size = 0);
[[nodiscard]] Bytes modelArchive(const Model& model, std::string_view place = {});
[[nodiscard]] Image drawModel(const Model& model, int pixels);
[[nodiscard]] Image squared(const Image& image);

}  // namespace stagekit
