#include "stagekit/play/test_photo.hpp"

#include <algorithm>
#include <format>

#include "play/saved_photos.hpp"
#include "stagekit/play/window.hpp"
#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/files.hpp"
#include "utility/crc32.hpp"

namespace stagekit::play {
namespace {

std::string plainName(const std::string& file, const std::string& test, const std::string& photo) {
    std::string out = std::format("{}_{}_{}", file, test, photo);
    std::ranges::replace(out, '/', '_');
    return out;
}

}  // namespace

std::string photoFile(const std::string& file, const std::string& test, const std::string& photo) {
    const std::string key = file + '\0' + test + '\0' + photo;
    return std::format("{}-{:08x}.png", plainName(file, test, photo),
                       crc32(Bytes(key.begin(), key.end())));
}

SavedPhoto savedPhoto(const std::filesystem::path& folder, const std::string& file,
                      const std::string& test, const std::string& photo) {
    return {.file = safePath(folder, photoFile(file, test, photo)),
            .older = safePath(folder, plainName(file, test, photo) + ".png")};
}

std::string compareTestPhoto(const std::filesystem::path& path, const SavedPhoto& saved) {
    if (saved.file.empty()) {
        return {};
    }
    if (!std::filesystem::exists(saved.file) && std::filesystem::exists(saved.older)) {
        return std::format(
            "the saved picture {} may belong to another test. Rename it to {} if it is this one, "
            "or remove it",
            saved.older.filename().string(), saved.file.filename().string());
    }
    return compareWithSaved(path, saved.file);
}

std::string takeTestPhoto(long process, const std::filesystem::path& path,
                          const SavedPhoto& saved) {
    captureWindow(process, path);
    return compareTestPhoto(path, saved);
}

}  // namespace stagekit::play
