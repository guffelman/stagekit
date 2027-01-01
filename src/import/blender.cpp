#include "stagekit/import/blender.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <nlohmann/json.hpp>

#include "import/blender_worker.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/project_paths.hpp"
#include "stagekit/utility/text.hpp"
#include "utility/embedded.hpp"

namespace stagekit {
namespace {

constexpr const char* kMacBlender = "/Applications/Blender.app/Contents/MacOS/Blender";
constexpr const char* kWindowsBlenders = "C:/Program Files/Blender Foundation";

BlenderWorker& worker() {
    static BlenderWorker out;
    return out;
}

void runScript(std::string_view script, const std::filesystem::path& source,
               const std::filesystem::path& target) {
    worker().run(script, newestVersion(source), target);
}

std::string baked(std::string_view script) {
    return std::string(embedded::kMovePictures) + std::string(embedded::kBakeColors) +
           std::string(script);
}

void runOnModels(std::string_view script, std::span<const PlacedModel> models,
                 const std::filesystem::path& target) {
    const TemporaryFolder temporary;
    const std::filesystem::path exported = temporary.path() / "models.glb";
    writeModels(exported, models);
    runScript(script, exported, target);
}

std::filesystem::path newestOnWindows() {
    std::filesystem::path newest;
    std::error_code missing;
    for (const auto& entry : std::filesystem::directory_iterator(kWindowsBlenders, missing)) {
        const auto program = entry.path() / "blender.exe";
        if (std::filesystem::is_regular_file(program)) {
            newest = std::max(newest, program);
        }
    }
    return newest;
}

}  // namespace

std::string blenderProgram() {
    if (const char* chosen = std::getenv("STAGEKIT_BLENDER"); chosen != nullptr) {
        return chosen;
    }
    if (std::filesystem::is_regular_file(kMacBlender)) {
        return kMacBlender;
    }
    const std::filesystem::path newest = newestOnWindows();
    return newest.empty() ? "blender" : newest.string();
}

void stopBlender() { worker().stop(); }

std::vector<std::string> liveBlender(const std::filesystem::path& blend,
                                     std::string_view surfaces) {
    std::string panel(embedded::kLivePanel);
    replaceAll(panel, "@kinds@", jsonText(surfaces));
    return {blenderProgram(), "--disable-autoexec", std::filesystem::absolute(blend).string(),
            "--python-expr", std::string(embedded::kLiveLink) + panel};
}

std::filesystem::path newestVersion(const std::filesystem::path& file) {
    if (lowerExtension(file) != ".blend") {
        return file;
    }
    const std::filesystem::path live =
        file.parent_path() / ("." + file.stem().string() + ".live.blend");
    std::error_code missing;
    const auto changed = std::filesystem::last_write_time(live, missing);
    if (missing || !std::filesystem::exists(file)) {
        return file;
    }
    return changed > std::filesystem::last_write_time(file) ? live : file;
}

void exportBlend(const std::filesystem::path& blend, const std::filesystem::path& target) {
    runScript(baked(embedded::kExportScene), blend, target);
}

void exportCharacter(const std::filesystem::path& blend, const std::filesystem::path& target) {
    runScript(baked(embedded::kExportCharacter), blend, target);
}

void exportCreature(const std::filesystem::path& blend, const std::filesystem::path& target) {
    runScript(baked(embedded::kExportCreature), blend, target);
}

void exportMotion(const std::filesystem::path& blend, const std::filesystem::path& target) {
    runScript(embedded::kExportMotion, blend, target);
}

void importMotion(const std::filesystem::path& source, const std::filesystem::path& target) {
    runScript(embedded::kImportMotion, source, target);
}

void convertToBlend(const std::filesystem::path& source, const std::filesystem::path& target) {
    runScript(embedded::kConvertBlend, source, target);
}

void convertToBlend(std::span<const PlacedModel> models, const std::filesystem::path& target) {
    runOnModels(embedded::kConvertBlend, models, target);
}

void packBlend(const std::filesystem::path& source, const std::filesystem::path& target) {
    runScript(embedded::kPackBlend, source, target);
}

void showAround(const std::filesystem::path& blend, std::span<const PlacedModel> models) {
    const std::string name = "." + blend.stem().string() + ".around.blend";
    runOnModels(embedded::kMakeAround, models, blend.parent_path() / name);
}

void makeBlend(const std::filesystem::path& target, const Character& character,
               std::span<const Clip> clips) {
    const TemporaryFolder temporary;
    const std::filesystem::path exported = temporary.path() / "character.glb";
    writeCharacter(exported, character, clips);
    const std::filesystem::path draft = temporary.path() / "character.blend";
    runScript(embedded::kMakeBlend, exported, draft);
    std::filesystem::create_directories(target.parent_path());
    std::filesystem::copy_file(draft, target);
}

}  // namespace stagekit
