#include "stagekit/game/disc.hpp"

#include "game/disc_source.hpp"

namespace stagekit {

Disc::Disc(const std::filesystem::path& path)
    : source_(std::filesystem::is_directory(path) ? openFolder(path) : openImage(path)),
      files_(source_->files()) {}

Disc::~Disc() = default;

Bytes Disc::read(std::string_view path) {
    const auto found = files_.find(path);
    if (found == files_.end()) {
        fail("{} is not on the disc", path);
    }
    return source_->read(*found);
}

Archive Disc::archive(std::string_view path) { return Archive::read(read(path)); }

}  // namespace stagekit
