#include "courage/level/project.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <utility>

#include "courage/level/mod_builder.hpp"
#include "courage/level/stage_file.hpp"
#include "game/links.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::level {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kPaintsShape = "paints.glb";

bool isProjectFile(const fs::path& path) { return path.extension() == kProjectExtension; }

fs::path rootOf(const fs::path& chosen) {
    const fs::path path = fs::absolute(chosen).lexically_normal();
    if (isProjectFile(path)) {
        return path.parent_path();
    }
    return path.has_filename() ? path : path.parent_path();
}

fs::path fileIn(const fs::path& root) {
    std::vector<fs::path> found;
    if (fs::is_directory(root)) {
        std::ranges::copy_if(
            fs::directory_iterator(root), std::back_inserter(found), [](const fs::path& path) {
                return isProjectFile(path) && !path.filename().string().starts_with("._");
            });
    }
    if (found.size() > 1) {
        fail("{} holds several projects, open one of their {} files", root.string(),
             kProjectExtension);
    }
    return found.empty() ? root / (root.filename().string() + std::string(kProjectExtension))
                         : found.front();
}

fs::path newRoot(fs::path chosen) {
    if (isProjectFile(chosen)) {
        chosen.replace_extension();
    }
    const fs::path root = rootOf(chosen);
    if (fs::exists(root) && !(fs::is_directory(root) && fs::is_empty(root))) {
        fail("{} is already in use, pick another name", root.string());
    }
    return root;
}

}  // namespace

Project::Project(const fs::path& chosen, fs::path shapes, StageLight firstLight)
    : root_(rootOf(chosen)),
      file_(isProjectFile(chosen) ? root_ / chosen.filename() : fileIn(root_)),
      shapes_(std::move(shapes)),
      firstLight_(std::move(firstLight)) {
    if (isSaved()) {
        info_ = readProjectInfo(file_);
        return;
    }
    info_ = newProjectInfo(file_.stem().string());
    info_.stages = exportedStages(root_);
}

Project Project::at(const fs::path& chosen) const {
    if (!fs::exists(chosen)) {
        fail("{} is not there any more", chosen.string());
    }
    return Project(chosen, shapes_, firstLight_);
}

Project Project::create(const fs::path& chosen) const {
    Project out(newRoot(chosen), shapes_, firstLight_);
    writeProjectInfo(out.file_, out.info_);
    return out;
}

Project Project::copyTo(const fs::path& chosen) const {
    const fs::path root = newRoot(chosen);
    if (std::ranges::mismatch(root_, root).in1 == root_.end()) {
        fail("a project cannot be copied into itself");
    }
    requireNoLinks(root_);
    fs::create_directories(root);
    for (const auto& entry : fs::directory_iterator(root_)) {
        if (!isProjectFile(entry.path()) && entry.path().filename() != kModFolder &&
            entry.path().filename() != kPlayFolder) {
            fs::copy(entry.path(), root / entry.path().filename(), fs::copy_options::recursive);
        }
    }
    Project out(root, shapes_, firstLight_);
    const std::string name = out.info_.mod.name;
    out.info_ = info_;
    out.info_.mod.name = name;
    out.info_.mod.id = newProjectInfo(name).mod.id;
    writeProjectInfo(out.file_, out.info_);
    return out;
}

bool Project::has(const std::string& stage) const {
    return std::ranges::find(info_.stages, stage) != info_.stages.end();
}

fs::path Project::folder(const std::string& stage) const {
    if (stage.empty()) {
        return root_;
    }
    fs::path out = safePath(root_, stage);
    courage::requireNoLinkTo(root_, out / "models");
    return out;
}

std::vector<std::string> Project::customStages() const {
    return stagekit::level::customStages(root_);
}

void Project::update(const std::function<void(ProjectInfo&)>& change) {
    ProjectInfo next = isSaved() ? readProjectInfo(file_) : info_;
    change(next);
    writeProjectInfo(file_, next);
    info_ = std::move(next);
}

void Project::setMod(const ModInfo& mod) {
    update([&](ProjectInfo& info) { info.mod = mod; });
}

void Project::setGame(const std::string& game) {
    if (!isSaved()) {
        info_.game = game;
        return;
    }
    update([&](ProjectInfo& info) { info.game = game; });
}

void Project::add(const std::string& stage) {
    update([&](ProjectInfo& info) {
        if (std::ranges::find(info.stages, stage) == info.stages.end()) {
            info.stages.push_back(stage);
        }
        info.open = stage;
    });
}

void Project::leaveOut(const std::string& stage) {
    update([&](ProjectInfo& info) { std::erase(info.stages, stage); });
}

fs::path Project::addShape(const std::string& stage, std::string_view file) const {
    const fs::path target = folder(stage) / "models" / file;
    fs::create_directories(target.parent_path());
    fs::copy_file(shapes_ / file, target, fs::copy_options::skip_existing);
    return target;
}

void Project::addPaints(const std::string& stage) const { addShape(stage, kPaintsShape); }

std::string Project::createStage() const {
    for (int number = 1;; ++number) {
        const std::string name = std::format("OWN{:02}", number);
        if (!fs::exists(folder(name))) {
            stagekit::level::createStage(folder(name), shapes_ / kPaintsShape, firstLight_);
            return name;
        }
    }
}

}  // namespace stagekit::level
