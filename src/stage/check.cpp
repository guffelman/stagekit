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

constexpr std::size_t kPlaceSize = 12;
constexpr std::size_t kPlacedRoom = 10;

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

std::size_t checkRoom(ByteView data) {
    const Archive archive = Archive::read(data);
    (void)archive.get("model.bmd");
    for (const auto& [name, model] : archive.files()) {
        if (name.ends_with(".bmd")) {
            checkModel(name, model);
        }
    }
    if (Layout::read(archive.get("room.dzr")).find("FILI") == nullptr) {
        fail("room.dzr has no FILI record");
    }
    return readCollision(archive).triangles.size();
}

void checkRoomList(ByteView stageLayout, const std::set<std::string>& built) {
    const Layout layout = Layout::read(stageLayout);
    const Layout::Chunk& places = *layout.find("MULT");
    const Reader in(places.data);
    for (std::size_t place = 0; place < places.count; ++place) {
        const std::string name = roomFile(in.at<std::uint8_t>(place * kPlaceSize + kPlacedRoom));
        if (!built.contains(name)) {
            fail("stage.dzs places {} but it was not built", name);
        }
    }
    const std::size_t count = readRooms(stageLayout).size();
    std::set<std::string> listed;
    for (unsigned room = 0; room < count; ++room) {
        listed.insert(roomFile(room));
    }
    for (const std::string& name : built) {
        if (!listed.contains(name)) {
            fail("{} was built but stage.dzs does not list it", name);
        }
    }
}

}  // namespace

StageReport checkStage(const std::map<std::string, Bytes>& files) {
    const auto common = files.find(std::string(kStageFile));
    if (common == files.end()) {
        fail("the stage has no {}", kStageFile);
    }
    const Archive archive = Archive::read(common->second);
    const ByteView listing = archive.get("stage.dzs");
    const Layout layout = Layout::read(listing);
    for (const char* tag : {"STAG", "RTBL", "MULT", "RCAM"}) {
        if (layout.find(tag) == nullptr) {
            fail("stage.dzs has no {} record", tag);
        }
    }
    StageReport report;
    std::set<std::string> built;
    for (const auto& [name, data] : files) {
        if (name.starts_with("R") && name.ends_with("_00.arc")) {
            try {
                report.triangles += checkRoom(data);
            } catch (const Error& error) {
                fail("{}: {}", name, error.what());
            }
            built.insert(name);
        }
    }
    checkRoomList(listing, built);
    report.rooms = built.size();
    return report;
}

ModReport checkMod(const std::filesystem::path& folder) {
    const std::filesystem::path stage = stageFolder(folder);
    std::map<std::string, Bytes> files;
    for (const auto& entry : std::filesystem::directory_iterator(stage)) {
        if (entry.is_regular_file()) {
            files[entry.path().filename().string()] = readFile(entry.path());
        }
    }
    return {checkStage(files), stage};
}

}  // namespace stagekit
