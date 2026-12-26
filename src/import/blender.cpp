#include "stagekit/import/blender.hpp"

#include <array>
#include <cctype>
#include <cstdlib>
#include <nlohmann/json.hpp>

#include "import/blender_worker.hpp"
#include "stagekit/stage/surface_kinds.hpp"
#include "stagekit/utility/files.hpp"
#include "utility/embedded.hpp"
#include "utility/text.hpp"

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

std::string baked(std::string_view script) {
    return std::string(embedded::kBakeColors) + std::string(script);
}

void runOnModels(std::string_view script, std::span<const PlacedModel> models,
                 const std::filesystem::path& target) {
    const TemporaryFolder temporary;
    const std::filesystem::path exported = temporary.path() / "models.glb";
    writeModels(exported, models);
    runScript(script, exported, target);
}

nlohmann::json surfaceTitles() {
    nlohmann::json surfaces = nlohmann::json::object();
    for (const auto& [name, kind] : SurfaceKinds::known().kinds) {
        surfaces[name] = kind.title;
    }
    nlohmann::json steps = nlohmann::json::object();
    for (const auto& [name, material] : SurfaceKinds::known().steps) {
        std::string title = name;
        title.front() = static_cast<char>(std::toupper(title.front()));
        steps[name] = title;
    }
    return {{"surfaces", surfaces}, {"steps", steps}};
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
    std::string panel(embedded::kLivePanel);
    replaceAll(panel, "@kinds@", nlohmann::json(surfaceTitles().dump()).dump());
    return {blenderProgram(), "--disable-autoexec", std::filesystem::absolute(blend).string(),
            "--python-expr", std::string(embedded::kLiveLink) + panel};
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
