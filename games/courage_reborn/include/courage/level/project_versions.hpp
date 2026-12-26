#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace stagekit::level {

inline constexpr std::string_view kVersionsFolder = ".versions";

using KeptFiles = std::map<std::string, std::string>;

struct ProjectVersion {
    int id = 0;
    std::string title;
    std::int64_t when = 0;
    bool automatic = false;
    KeptFiles files;
};

struct FileChanges {
    std::vector<std::string> added;
    std::vector<std::string> changed;
    std::vector<std::string> removed;
};

[[nodiscard]] FileChanges changesBetween(const KeptFiles& before, const KeptFiles& after);

class ProjectVersions {
public:
    explicit ProjectVersions(std::filesystem::path root) : root_(std::move(root)) {}

    [[nodiscard]] std::vector<ProjectVersion> all() const;
    [[nodiscard]] KeptFiles filesNow() const;

    ProjectVersion keep(const std::string& title, bool automatic = false) const;
    void goBack(int id) const;
    void bringBack(int id, const std::string& file) const;
    void forget(int id) const;

private:
    [[nodiscard]] std::filesystem::path recordOf(int id) const;
    [[nodiscard]] std::filesystem::path contentOf(const std::string& print) const;
    [[nodiscard]] ProjectVersion read(int id) const;
    void restore(const KeptFiles& wanted, const FileChanges& changes) const;

    std::filesystem::path root_;
};

}  // namespace stagekit::level
