#pragma once

#include <filesystem>
#include <span>

#include <nlohmann/json.hpp>

#include "stagekit/formats/image.hpp"

namespace stagekit::exporter {

using Json = nlohmann::json;

class GlbFile {
public:
    enum class Target { None, Vertices, Indices };

    GlbFile();

    [[nodiscard]] Json& root() { return root_; }
    std::size_t add(const char* list, Json item);
    std::size_t addFloats(std::span<const float> values, std::size_t components, Target target);
    std::size_t addJoints(std::span<const std::uint16_t> values);
    std::size_t addIndices(std::span<const std::uint32_t> values);
    std::size_t addImage(const Image& image);
    void save(const std::filesystem::path& file);

private:
    std::size_t addBufferView(ByteView data, Target target);

    Json root_;
    Bytes data_;
};

}  // namespace stagekit::exporter
