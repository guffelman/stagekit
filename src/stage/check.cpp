#include "stagekit/stage/check.hpp"

#include <set>
#include <vector>

#include "formats/stage_files.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/collision.hpp"
#include "stagekit/formats/layout.hpp"
#include "stagekit/formats/model.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

std::filesystem::path stageFolder(const std::filesystem::path& mod) {
    const std::filesystem::path stages = mod / kModStages;
    std::vector<std::filesystem::path> found;
    if (std::filesystem::is_directory(stages)) {
        for (const auto& entry : std::filesystem::directory_iterator(stages)) {
            if (std::filesystem::is_regular_file(entry.path() / kStageFile)) {
                found.push_back(entry.path());
            }
        }
    }
    if (found.size() != 1) {
        fail("{} must hold exactly one stage, found {}", mod.string(), found.size());
    }
    return found.front();
}

void checkModel(const std::string& name, ByteView data) {
    std::set<std::size_t> used;
    for (const Mesh& mesh : Model::read(data).meshes) {
        if (!used.insert(mesh.material).second) {
            fail("{}: two shapes share a material entry, the game would hang loading it", name);
        }
    }
}

std::size_t checkRoom(const std::filesystem::path& path) {
    const Archive archive = Archive::read(readFile(path));
    (void)archive.get("model.bmd");
    for (const auto& [name, data] : archive.files()) {
        if (name.ends_with(".bmd")) {
            checkModel(name, data);
        }
    }
    if (Layout::read(archive.get("room.dzr")).find("FILI") == nullptr) {
        fail("room.dzr has no FILI record");
    }
    return Collision::readKcl(archive.get("room.kcl"), archive.get("room.plc")).triangles.size();
}

}  // namespace

ModReport checkMod(const std::filesystem::path& folder) {
    ModReport report;
    report.stage = stageFolder(folder);
    const Archive stage = Archive::read(readFile(report.stage / kStageFile));
    const Layout layout = Layout::read(stage.get("stage.dzs"));
    for (const char* tag : {"STAG", "RTBL", "MULT", "RCAM"}) {
        if (layout.find(tag) == nullptr) {
            fail("stage.dzs has no {} record", tag);
        }
    }
    for (const auto& entry : std::filesystem::directory_iterator(report.stage)) {
        const std::string name = entry.path().filename().string();
        if (name.starts_with("R") && name.ends_with("_00.arc")) {
            try {
                report.triangles += checkRoom(entry.path());
            } catch (const Error& error) {
                fail("{}: {}", name, error.what());
            }
            ++report.rooms;
        }
    }
    const std::size_t listed = layout.find("MULT")->count;
    if (report.rooms != listed) {
        fail("stage.dzs lists {} rooms but {} were built", listed, report.rooms);
    }
    return report;
}

}  // namespace stagekit
