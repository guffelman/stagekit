#include "stagekit/game/disc.hpp"

#include <algorithm>

#include "game/disc_source.hpp"
#include "utility/text.hpp"

namespace stagekit {

Disc::Disc(const std::filesystem::path& path)
    : source_(std::filesystem::is_directory(path) ? openFolder(path) : openImage(path)),
      files_(source_->files()) {}

Disc::~Disc() = default;

Bytes Disc::read(std::string_view path) {
    auto found = files_.find(path);
    if (found == files_.end()) {
        found =
            std::ranges::find(files_, lower(path), [](const auto& file) { return lower(file); });
    }
    if (found == files_.end()) {
        fail("{} is not on the disc", path);
    }
    return source_->read(*found);
}

Archive Disc::archive(std::string_view path) { return Archive::read(read(path)); }

}  // namespace stagekit
