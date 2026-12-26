#pragma once

#include <filesystem>
#include <string>

#include "stagekit/formats/image.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit {

struct ConvertOptions {
    float size = 0;
    int pixels = 0;
    std::string format;
};

[[nodiscard]] Model gameModel(const std::filesystem::path& file, float size = 0);
[[nodiscard]] Bytes modelArchive(const Model& model);
[[nodiscard]] Image drawModel(const Model& model, int pixels);
[[nodiscard]] Image squared(const Image& image);
void convertFile(const std::filesystem::path& source, const std::filesystem::path& target,
                 const ConvertOptions& options = {});

}  // namespace stagekit
