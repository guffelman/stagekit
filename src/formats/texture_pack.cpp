#include "stagekit/formats/texture_pack.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <string>
#include <vector>

#include "formats/model_blocks.hpp"
#include "stagekit/utility/text.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kPrefix = "tex1_";
constexpr std::string_view kSmallerCopy = "mip";
constexpr std::string_view kMaterialMark = ".mat.";
constexpr std::size_t kHashDigits = 16;
constexpr std::array<std::string_view, 6> kPictures{".dds", ".png", ".tga",
                                                    ".bmp", ".jpg", ".jpeg"};

std::vector<std::string_view> partsOf(std::string_view name) {
    std::vector<std::string_view> out;
    while (!name.empty()) {
        const std::size_t end = std::min(name.find('_'), name.size());
        out.push_back(name.substr(0, end));
        name.remove_prefix(std::min(end + 1, name.size()));
    }
    return out;
}

std::optional<std::uint64_t> toHash(std::string_view part) {
    std::uint64_t value = 0;
    const char* end = part.data() + part.size();
    const auto [stop, error] = std::from_chars(part.data(), end, value, 16);
    if (part.size() != kHashDigits || error != std::errc{} || stop != end) {
        return std::nullopt;
    }
    return value;
}

bool isPicture(const fs::path& file) {
    return std::ranges::find(kPictures, lower(file.extension().string())) != kPictures.end();
}

std::optional<TextureKey> keyIn(const fs::path& file) {
    const std::string name = file.stem().string();
    if (!isPicture(file) || !name.starts_with(kPrefix) ||
        file.filename().string().find(kMaterialMark) != std::string::npos) {
        return std::nullopt;
    }
    std::vector<std::uint64_t> hashes;
    for (const std::string_view part : partsOf(std::string_view(name).substr(kPrefix.size()))) {
        if (part.starts_with(kSmallerCopy)) {
            return std::nullopt;
        }
        if (const auto hash = toHash(part)) {
            hashes.push_back(*hash);
        }
    }
    if (hashes.empty()) {
        return std::nullopt;
    }
    return TextureKey{hashes[0], hashes.size() > 1 ? hashes[1] : 0};
}

}  // namespace

TextureKey keyOf(const Texture& texture) {
    if (texture.external()) {
        return {};
    }
    return {xxHash64(model::largestLevel(texture)),
            texture.palette.empty() ? 0 : xxHash64(texture.palette)};
}

TexturePack TexturePack::read(const fs::path& folder) {
    std::vector<fs::path> files;
    for (const auto& entry : fs::recursive_directory_iterator(folder)) {
        if (entry.is_regular_file()) {
            files.push_back(entry.path());
        }
    }
    std::ranges::sort(files);
    TexturePack out;
    for (fs::path& file : files) {
        if (const auto key = keyIn(file)) {
            out.files_.try_emplace(*key, std::move(file));
        }
    }
    return out;
}

std::optional<fs::path> TexturePack::find(const TextureKey& key) const {
    for (const TextureKey& wanted : {key, TextureKey{key.image, 0}}) {
        if (const auto found = files_.find(wanted); found != files_.end()) {
            return found->second;
        }
    }
    const auto first = files_.lower_bound({key.image, 0});
    const bool known = key.palette != 0 && first != files_.end() && first->first.image == key.image;
    if (!known ||
        (std::next(first) != files_.end() && std::next(first)->first.image == key.image)) {
        return std::nullopt;
    }
    return first->second;
}

}  // namespace stagekit
