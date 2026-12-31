#include "stagekit/project/project_versions.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>
#include <ranges>
#include <set>
#include <utility>

#include "stagekit/project/project_info.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit {
namespace {

using nlohmann::json;
namespace fs = std::filesystem;

constexpr std::string_view kContents = "files";
constexpr std::string_view kBuilt = "built";
constexpr std::string_view kViews = "editor.json";
constexpr std::string_view kRecord = ".json";
constexpr std::string_view kStage = "stage.json";

std::string printOf(ByteView data) {
    return std::format("{:016x}-{}", xxHash64(data), data.size());
}

bool isPrint(std::string_view print) {
    return !print.empty() && print.find_first_not_of("0123456789abcdef-") == std::string_view::npos;
}

bool isMade(const fs::path& root, const fs::path& path) {
    const fs::path parent = path.parent_path();
    const bool isBuilt = path.filename() == kBuilt && !parent.empty() &&
                         !parent.has_parent_path() && fs::is_directory(root / path) &&
                         fs::is_regular_file(root / parent / kStage);
    return path == kModFolder || path == kPlayFolder || path == kViews || isBuilt;
}

std::optional<int> idOf(const fs::path& record) {
    const std::string name = record.stem().string();
    int id = 0;
    const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), id);
    const bool isNumber = error == std::errc() && end == name.data() + name.size();
    return record.extension() == kRecord && isNumber ? std::optional(id) : std::nullopt;
}

std::int64_t secondsNow() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::seconds>(now).count();
}

void dropEmptyFolders(const fs::path& root, fs::path folder) {
    while (folder != root && fs::is_directory(folder) && fs::is_empty(folder)) {
        fs::remove(folder);
        folder = folder.parent_path();
    }
}

void requireFree(const fs::path& root, const fs::path& path, const std::set<std::string>& leaving) {
    const fs::path target = safePath(root, path);
    const auto stays = [&](const fs::path& file) {
        return !leaving.contains(file.lexically_relative(root).generic_string());
    };
    for (fs::path above = path.parent_path(); !above.empty(); above = above.parent_path()) {
        if (fs::is_regular_file(root / above) && stays(root / above)) {
            fail("{} is a file now, so {} cannot be put back. Give {} another name first",
                 above.string(), path.string(), above.string());
        }
    }
    if (!fs::is_directory(target)) {
        return;
    }
    for (const auto& entry : fs::recursive_directory_iterator(target)) {
        if (!entry.is_directory() && stays(entry.path())) {
            fail(
                "{} is a folder now, and {} in it would be lost. Give the folder another name "
                "first",
                path.string(), entry.path().lexically_relative(root).string());
        }
    }
}

class Moves {
public:
    void move(const fs::path& from, const fs::path& to) {
        fs::create_directories(to.parent_path());
        fs::rename(from, to);
        done_.emplace_back(from, to);
    }

    [[nodiscard]] bool undo() {
        bool isWhole = true;
        for (const auto& [from, to] : done_ | std::views::reverse) {
            std::error_code problem;
            fs::create_directories(from.parent_path(), problem);
            fs::rename(to, from, problem);
            isWhole = isWhole && !problem;
        }
        done_.clear();
        return isWhole;
    }

private:
    std::vector<std::pair<fs::path, fs::path>> done_;
};

}  // namespace

FileChanges changesBetween(const KeptFiles& before, const KeptFiles& after) {
    FileChanges out;
    for (const auto& [path, print] : after) {
        const auto old = before.find(path);
        if (old == before.end()) {
            out.added.push_back(path);
        } else if (old->second != print) {
            out.changed.push_back(path);
        }
    }
    for (const auto& [path, print] : before) {
        if (!after.contains(path)) {
            out.removed.push_back(path);
        }
    }
    return out;
}

fs::path ProjectVersions::recordOf(int id) const {
    return root_ / kVersionsFolder / (std::to_string(id) + std::string(kRecord));
}

fs::path ProjectVersions::contentOf(const std::string& print) const {
    return root_ / kVersionsFolder / kContents / print;
}

ProjectVersion ProjectVersions::read(int id) const {
    if (!fs::exists(recordOf(id))) {
        fail("version {} is not there any more", id);
    }
    const json in = parseJson(readText(recordOf(id)));
    return {id, in.at("title"), in.at("when"), in.at("automatic"), in.at("files")};
}

std::vector<ProjectVersion> ProjectVersions::all() const {
    std::vector<ProjectVersion> out;
    if (!fs::is_directory(root_ / kVersionsFolder)) {
        return out;
    }
    for (const auto& entry : fs::directory_iterator(root_ / kVersionsFolder)) {
        if (const std::optional<int> id = idOf(entry.path())) {
            out.push_back(read(*id));
        }
    }
    std::ranges::sort(out, std::ranges::greater(), &ProjectVersion::id);
    return out;
}

KeptFiles ProjectVersions::filesNow() const {
    KeptFiles out;
    for (auto entry = fs::recursive_directory_iterator(root_);
         entry != fs::recursive_directory_iterator(); ++entry) {
        const fs::path path = entry->path().lexically_relative(root_);
        if (path.filename().string().starts_with('.') || isMade(root_, path)) {
            entry.disable_recursion_pending();
        } else if (entry->is_symlink()) {
            fail("{} is a link to another place, so it cannot be kept in a version", path.string());
        } else if (entry->is_regular_file()) {
            out[path.generic_string()] = printOf(readFile(entry->path()));
        }
    }
    return out;
}

ProjectVersion ProjectVersions::keep(const std::string& title, bool automatic) const {
    const std::vector<ProjectVersion> before = all();
    ProjectVersion out{before.empty() ? 1 : before.front().id + 1, title, secondsNow(), automatic,
                       filesNow()};
    for (const auto& [path, print] : out.files) {
        if (!fs::exists(contentOf(print))) {
            replaceFile(contentOf(print), readFile(root_ / path));
        }
    }
    const json record = {{"title", out.title},
                         {"when", out.when},
                         {"automatic", out.automatic},
                         {"files", out.files}};
    replaceText(recordOf(out.id), record.dump(2));
    return out;
}

void ProjectVersions::restore(const KeptFiles& wanted, const FileChanges& changes) const {
    const std::set<std::string> leaving(changes.removed.begin(), changes.removed.end());
    for (const std::string& path : changes.added) {
        requireFree(root_, path, leaving);
    }
    const TemporaryFolder work(root_ / kVersionsFolder);
    const fs::path fresh = work.path() / "new";
    const fs::path old = work.path() / "old";
    std::vector<std::string> wantedPaths;
    for (const auto* paths : {&changes.added, &changes.changed}) {
        for (const std::string& path : *paths) {
            const std::string& print = wanted.at(path);
            if (!isPrint(print) || !fs::exists(contentOf(print))) {
                fail("the kept copy of {} is missing, so nothing was changed", path);
            }
            const Bytes data = readFile(contentOf(print));
            if (printOf(data) != print) {
                fail("the kept copy of {} is damaged, so nothing was changed", path);
            }
            writeFile(safePath(fresh, path), data);
            wantedPaths.push_back(path);
        }
    }
    Moves moves;
    try {
        for (const std::string& path : changes.removed) {
            moves.move(root_ / path, old / path);
        }
        for (const std::string& path : changes.removed) {
            dropEmptyFolders(root_, (root_ / path).parent_path());
        }
        for (const std::string& path : wantedPaths) {
            const fs::path target = safePath(root_, path);
            if (fs::exists(target)) {
                moves.move(target, old / path);
            }
            moves.move(fresh / path, target);
        }
    } catch (const std::exception& error) {
        const bool isWhole = moves.undo();
        for (const std::string& path : wantedPaths) {
            dropEmptyFolders(root_, (root_ / path).parent_path());
        }
        if (!isWhole) {
            fail("the project could not be put back completely, go back to its newest version: {}",
                 error.what());
        }
        fail("nothing was changed: {}", error.what());
    }
}

void ProjectVersions::goBack(int id) const {
    const ProjectVersion wanted = read(id);
    const ProjectVersion now = keep(std::format("Before going back to \"{}\"", wanted.title), true);
    restore(wanted.files, changesBetween(now.files, wanted.files));
}

void ProjectVersions::bringBack(int id, const std::string& file) const {
    const ProjectVersion wanted = read(id);
    if (!wanted.files.contains(file)) {
        fail("{} is not in that version", file);
    }
    const ProjectVersion now = keep(std::format("Before bringing back {}", file), true);
    KeptFiles next = now.files;
    next[file] = wanted.files.at(file);
    restore(next, changesBetween(now.files, next));
}

void ProjectVersions::forget(int id) const {
    fs::remove(recordOf(id));
    std::set<std::string> used;
    for (const ProjectVersion& version : all()) {
        for (const auto& [path, print] : version.files) {
            used.insert(print);
        }
    }
    std::vector<fs::path> unused;
    for (const auto& entry : fs::directory_iterator(root_ / kVersionsFolder / kContents)) {
        if (!used.contains(entry.path().filename().string())) {
            unused.push_back(entry.path());
        }
    }
    for (const fs::path& path : unused) {
        fs::remove(path);
    }
}

}  // namespace stagekit
