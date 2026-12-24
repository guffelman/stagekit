#pragma once

#include <compare>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string_view>

#include "stagekit/formats/model.hpp"

namespace stagekit {

struct TextureKey {
    std::uint64_t image = 0;
    std::uint64_t palette = 0;
    auto operator<=>(const TextureKey&) const = default;
};

[[nodiscard]] TextureKey keyOf(const Texture& texture);

class TexturePack {
public:
    [[nodiscard]] static TexturePack read(const std::filesystem::path& folder);

    [[nodiscard]] std::optional<std::filesystem::path> find(const TextureKey& key) const;
    [[nodiscard]] std::size_t size() const { return files_.size(); }

private:
    std::map<TextureKey, std::filesystem::path> files_;
};

}  // namespace stagekit
