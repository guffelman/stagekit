#include "play/saved_photos.hpp"

#include <cstdlib>
#include <format>

#include "stagekit/import/image_file.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::play {
namespace {

constexpr int kColumns = 32;
constexpr int kRows = 18;
constexpr std::size_t kChannels = 3;
constexpr int kLargestChange = 72;
constexpr double kMostChanged = 0.08;

Image smallCopy(const std::filesystem::path& path) {
    return importer::decodeImage(readFile(path)).scaled(kColumns, kRows);
}

bool hasChanged(const Color& before, const Color& after) {
    int change = 0;
    for (std::size_t channel = 0; channel < kChannels; ++channel) {
        change += std::abs(before[channel] - after[channel]);
    }
    return change > kLargestChange;
}

}  // namespace

std::string compareWithSaved(const std::filesystem::path& photo,
                             const std::filesystem::path& saved) {
    if (!std::filesystem::exists(saved)) {
        std::filesystem::create_directories(saved.parent_path());
        std::filesystem::copy_file(photo, saved);
        return {};
    }
    const Image before = smallCopy(saved);
    const Image after = smallCopy(photo);
    int changed = 0;
    for (std::size_t index = 0; index < before.pixels.size(); ++index) {
        changed += hasChanged(before.pixels[index], after.pixels[index]) ? 1 : 0;
    }
    const double share = static_cast<double>(changed) / (kColumns * kRows);
    if (share <= kMostChanged) {
        return {};
    }
    return std::format("{:.0f}% of the picture {} changed", share * 100, photo.filename().string());
}

}  // namespace stagekit::play
