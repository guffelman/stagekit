#pragma once

#include <filesystem>
#include <string>

namespace stagekit::play {

struct SavedPhoto {
    std::filesystem::path file;
    std::filesystem::path older;
};

[[nodiscard]] std::string photoFile(const std::string& file, const std::string& test,
                                    const std::string& photo);
[[nodiscard]] SavedPhoto savedPhoto(const std::filesystem::path& folder, const std::string& file,
                                    const std::string& test, const std::string& photo);
[[nodiscard]] std::string compareTestPhoto(const std::filesystem::path& path,
                                           const SavedPhoto& saved);
[[nodiscard]] std::string takeTestPhoto(long process, const std::filesystem::path& path,
                                        const SavedPhoto& saved);

}  // namespace stagekit::play
