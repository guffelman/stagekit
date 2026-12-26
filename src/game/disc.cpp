#include "stagekit/game/disc.hpp"

#include <algorithm>

#include "game/disc_source.hpp"
#include "stagekit/utility/text.hpp"

namespace stagekit {

Disc::Disc(const std::filesystem::path& path)
    : source_(std::filesystem::is_directory(path) ? openFolder(path) : openImage(path)),
      files_(source_->files()) {}

Disc::~Disc() = default;

const std::string* Disc::find(std::string_view path) const {
    auto found = files_.find(path);
    if (found == files_.end()) {
        found =
            std::ranges::find(files_, lower(path), [](const auto& file) { return lower(file); });
    }
    return found == files_.end() ? nullptr : &*found;
}

bool Disc::has(std::string_view path) const { return find(path) != nullptr; }

Bytes Disc::read(std::string_view path) {
    const std::string* file = find(path);
    if (file == nullptr) {
        fail("{} is not on the disc", path);
    }
    return source_->read(*file);
}

Archive Disc::archive(std::string_view path) { return Archive::read(read(path)); }

}  // namespace stagekit
