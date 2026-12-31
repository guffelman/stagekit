#include "game/links.hpp"

#include "stagekit/utility/error.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;

void requireNoLink(const fs::path& path) {
    if (fs::is_symlink(path)) {
        fail("{} is a link to another place. Put the real files there instead", path.string());
    }
}

}  // namespace

void requireNoLinkTo(const fs::path& root, const fs::path& path) {
    fs::path at = root;
    for (const fs::path& part : path.lexically_relative(root)) {
        at /= part;
        requireNoLink(at);
    }
}

void requireInside(const fs::path& root, const fs::path& folder) {
    requireNoLinkTo(root, folder);
    if (!fs::is_directory(folder)) {
        return;
    }
    for (const auto& entry : fs::recursive_directory_iterator(folder)) {
        requireNoLink(entry.path());
    }
}

}  // namespace stagekit::courage
