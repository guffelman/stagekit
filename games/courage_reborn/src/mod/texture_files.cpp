#include "mod/texture_files.hpp"

#include <algorithm>
#include <format>
#include <set>
#include <string>
#include <system_error>
#include <vector>

#include "game/links.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kTextures = "textures";

void linkFile(const fs::path& from, const fs::path& to) {
    if (fs::exists(to)) {
        if (fs::equivalent(from, to)) {
            return;
        }
        fs::remove(to);
    }
    fs::create_directories(to.parent_path());
    std::error_code otherDisk;
    fs::create_hard_link(from, to, otherDisk);
    if (otherDisk) {
        fs::copy_file(from, to);
    }
}

void linkFolder(const fs::path& from, const fs::path& to) {
    requireInside(from.parent_path(), from);
    std::set<fs::path> wanted;
    for (const auto& entry : fs::recursive_directory_iterator(from)) {
        if (entry.is_regular_file()) {
            const fs::path file = to / entry.path().lexically_relative(from);
            linkFile(entry.path(), file);
            wanted.insert(file);
        }
    }
    std::vector<fs::path> old;
    for (const auto& entry : fs::recursive_directory_iterator(to)) {
        if (entry.is_regular_file() && !wanted.contains(entry.path())) {
            old.push_back(entry.path());
        }
    }
    for (const fs::path& file : old) {
        fs::remove(file);
    }
}

std::vector<std::string> packNames(const Mod& mod) {
    std::vector<std::string> out;
    for (const fs::path& pack : mod.texturePacks) {
        out.push_back(std::format("{:02}_{}", out.size() + 1, pack.filename().string()));
    }
    return out;
}

void removeOthers(const fs::path& folder, const std::vector<std::string>& kept) {
    if (!fs::is_directory(folder)) {
        return;
    }
    std::vector<fs::path> old;
    for (const auto& entry : fs::directory_iterator(folder)) {
        if (std::ranges::find(kept, entry.path().filename().string()) == kept.end()) {
            old.push_back(entry.path());
        }
    }
    for (const fs::path& path : old) {
        fs::remove_all(path);
    }
}

}  // namespace

void writeTextures(const Mod& mod, const fs::path& folder) {
    const std::vector<std::string> names = packNames(mod);
    removeOthers(folder / kTextures, names);
    for (std::size_t index = 0; index < names.size(); ++index) {
        linkFolder(mod.texturePacks[index], folder / kTextures / names[index]);
    }
}

}  // namespace stagekit::courage
