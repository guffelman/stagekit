#pragma once

#include <filesystem>
#include <string_view>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

[[nodiscard]] Bytes readFile(const std::filesystem::path& path);
[[nodiscard]] std::string readText(const std::filesystem::path& path);
void writeFile(const std::filesystem::path& path, ByteView data);
void writeText(const std::filesystem::path& path, std::string_view text);
void replaceFile(const std::filesystem::path& path, ByteView data);
void replaceText(const std::filesystem::path& path, std::string_view text);
[[nodiscard]] bool isFolderName(std::string_view name);
[[nodiscard]] std::filesystem::path safePath(const std::filesystem::path& folder,
                                             const std::filesystem::path& name);
void requireNoLinks(const std::filesystem::path& folder);
void replaceAll(std::string& text, std::string_view key, std::string_view value);

[[nodiscard]] std::filesystem::path cacheFolder();

class TemporaryFolder {
public:
    explicit TemporaryFolder(
        const std::filesystem::path& parent = std::filesystem::temp_directory_path());
    ~TemporaryFolder();
    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

}  // namespace stagekit
