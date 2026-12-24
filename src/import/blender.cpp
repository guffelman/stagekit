#include "stagekit/import/blender.hpp"

#include <array>
#include <cstdlib>

#include "import/blender_worker.hpp"
#include "stagekit/utility/files.hpp"
#include "utility/embedded.hpp"

namespace stagekit {
namespace {

constexpr std::array<const char*, 2> kBlenderPaths{
    "/Applications/Blender.app/Contents/MacOS/Blender",
    "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe"};

void runScript(std::string_view script, const std::filesystem::path& source,
               const std::filesystem::path& target) {
    static BlenderWorker worker;
    worker.run(script, newestVersion(source), target);
}

}  // namespace

std::string blenderProgram() {
    if (const char* chosen = std::getenv("STAGEKIT_BLENDER"); chosen != nullptr) {
        return chosen;
    }
    for (const char* path : kBlenderPaths) {
        if (std::filesystem::is_regular_file(path)) {
            return path;
        }
    }
    return "blender";
}

std::vector<std::string> liveBlender(const std::filesystem::path& blend) {
    return {blenderProgram(), "--disable-autoexec", std::filesystem::absolute(blend).string(),
            "--python-expr", std::string(embedded::kLiveLink)};
}

std::filesystem::path newestVersion(const std::filesystem::path& file) {
    if (file.extension() != ".blend") {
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
    runScript(embedded::kExportScene, blend, target);
}

void exportCharacter(const std::filesystem::path& blend, const std::filesystem::path& target) {
    runScript(embedded::kExportCharacter, blend, target);
}

void exportMotion(const std::filesystem::path& blend, const std::filesystem::path& target) {
    runScript(embedded::kExportMotion, blend, target);
}

void importMotion(const std::filesystem::path& source, const std::filesystem::path& target) {
    runScript(embedded::kImportMotion, source, target);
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
