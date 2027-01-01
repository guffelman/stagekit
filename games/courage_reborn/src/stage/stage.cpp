#include "courage/stage/stage.hpp"

#include <algorithm>
#include <cmath>

#include "courage/import/texture_list.hpp"
#include "courage/stage/talk.hpp"
#include "courage/stage/twin_room.hpp"
#include "game/stage_files.hpp"
#include "stage/angle.hpp"
#include "stage/default_environment.hpp"
#include "stage/lamp_records.hpp"
#include "stagekit/formats/picture_moves.hpp"

namespace stagekit {
namespace {

constexpr std::uint32_t kPlayerParams = 0xFF000000;
constexpr std::uint32_t kRoomFlags = 0x1FE00008;
constexpr std::uint32_t kLayers = 15;
constexpr std::uint8_t kRoomListed = 0xC0;
constexpr std::uint16_t kRoomMessage = 7001;

constexpr unsigned kMiniMap = 3;
constexpr unsigned kParticles = 10;
constexpr unsigned kUpButton = 3;
constexpr std::uint32_t kNoHour = 0xFF00;
constexpr std::uint8_t kNoWarp = 0xFF;
constexpr std::uint16_t kCullDistance = 6000;
constexpr std::int16_t kGapLevel = 700;
constexpr std::int16_t kRangeUp = 600;
constexpr std::int16_t kRangeDown = 200;
constexpr std::uint32_t kStageFlags = 0x0FF00000;
constexpr std::array<std::uint32_t, 2> kCameraParams{0x0032FFFF, 0x3FFFFFFF};

std::string folderFor(std::string_view file) {
    const std::string_view kind = file.substr(file.rfind('.') + 1);
    return std::string(kind == "bmd" ? "bmdr" : kind);
}

void addCameras(Layout& layout) {
    Writer cameras;
    for (const StageCamera& camera : kStageCameras) {
        cameras.putFixedText(camera.name, 16);
        for (const std::uint32_t params : kCameraParams) {
            cameras.put<std::uint32_t>(params);
        }
    }
    layout.add("RCAM", static_cast<std::uint32_t>(kStageCameras.size()), cameras.take());
}

Bytes packSettings(const StageSettings& settings) {
    Writer out;
    out.put<float>(settings.nearPlane);
    out.put<float>(settings.farPlane);
    out.put<std::uint8_t>(cameraNumber(settings.camera));
    out.put<std::uint8_t>(settings.saveSlot << 1U);
    out.put<std::uint16_t>(kMiniMap << 13U | kParticles << 3U | kUpButton);
    out.put<std::uint32_t>(kStageFlags | static_cast<std::uint32_t>(settings.kind) << 16U |
                           kNoHour);
    out.put<std::uint8_t>(kNoWarp);
    out.put<std::uint8_t>(0xFF);
    out.put<std::uint16_t>(kCullDistance);
    out.fill(6, 0xFF);
    out.put<std::int16_t>(kGapLevel);
    out.put<std::int16_t>(kRangeUp);
    out.put<std::int16_t>(kRangeDown);
    out.fill(8);
    out.put<std::uint8_t>(kOwnTalkGroup);
    out.put<std::uint8_t>(0xFF);
    out.put<std::uint16_t>(0);
    out.fill(16, 0xFF);
    return out.take();
}

Bytes packSpawns(const Room& room) {
    Writer out;
    for (const Spawn& spawn : room.spawns()) {
        ActorRecord{"Link",
                    kPlayerParams | room.id(),
                    spawn.position,
                    {0, toAngle(spawn.yaw), static_cast<std::int16_t>(spawn.id)}}
            .write(out);
    }
    return out.take();
}

Bytes packActors(const Room& room) {
    Writer out;
    for (const Actor& actor : room.actors()) {
        ActorRecord{actor.name,
                    actor.params,
                    actor.position,
                    {toAngle(actor.degrees.x), toAngle(actor.degrees.y), toAngle(actor.degrees.z)}}
            .write(out);
    }
    return out.take();
}

Bytes packExits(const std::vector<Exit>& exits) {
    Writer out;
    for (const Exit& exit : exits) {
        ExitRecord{.stage = exit.stage,
                   .spawn = static_cast<std::uint8_t>(exit.spawn),
                   .room = static_cast<std::uint8_t>(exit.room),
                   .layer = static_cast<std::uint8_t>(exit.layer)}
            .write(out);
    }
    return out.take();
}

}  // namespace

void checkStageName(std::string_view name) {
    const bool plain = std::ranges::all_of(name, [](unsigned char c) {
        return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    });
    if (name.empty() || name.size() > kMaxNameLength || !plain) {
        fail("stage name '{}' must be 1 to 7 capital letters, digits or underscores", name);
    }
}

void checkSettings(const StageSettings& settings) {
    if (std::ranges::find(kFreeSaveSlots, settings.saveSlot) == kFreeSaveSlots.end()) {
        fail("save slot {} is used by the original game", settings.saveSlot);
    }
    if (!(settings.nearPlane > 0) || !(settings.farPlane > settings.nearPlane) ||
        std::isinf(settings.farPlane)) {
        fail("the view distance {} to {} is not usable", settings.nearPlane, settings.farPlane);
    }
}

void checkExit(const Exit& exit, std::size_t before) {
    if (exit.layer > 0xF || exit.spawn > kMaxSpawn || exit.room >= kMaxRooms) {
        fail("exit to {} has a room, spawn or layer out of range", exit.stage);
    }
    if (before >= kNoExit) {
        fail("a stage can have at most {} exits", kNoExit);
    }
}

Stage::Stage(std::string name, std::string title)
    : name_(std::move(name)), title_(std::move(title)), environment_(defaultEnvironment()) {
    checkStageName(name_);
}

Room& Stage::room(unsigned id) {
    if (id >= kMaxRooms) {
        fail("room number must be 0 to {}, not {}", kMaxRooms - 1, id);
    }
    const auto found = std::ranges::find(rooms_, id, &Room::id);
    if (found != rooms_.end()) {
        return *found;
    }
    return rooms_.emplace_back(id);
}

void Stage::setSettings(const StageSettings& settings) {
    checkSettings(settings);
    settings_ = settings;
}

void Stage::setFootstep(unsigned material, unsigned variant, unsigned sound) {
    if (material >= 16 || variant >= kFootstepVariants || sound > 0xFE) {
        fail("footstep material {} variant {} sound {} is out of range", material, variant, sound);
    }
    footsteps_[material * kFootstepVariants + variant] = static_cast<std::uint8_t>(sound);
}

unsigned Stage::addExit(const Exit& exit) {
    checkExit(exit, exits_.size());
    exits_.push_back(exit);
    return static_cast<unsigned>(exits_.size() - 1);
}

Bytes Stage::stageLayout() const {
    Layout layout;
    layout.add("STAG", 1, packSettings(settings_));
    Writer offsets;
    unsigned last = 0;
    for (const Room& room : rooms_) {
        offsets.fill(10);
        offsets.put<std::uint8_t>(room.id());
        offsets.put<std::uint8_t>(0);
        last = std::max(last, room.id());
    }
    layout.add("MULT", static_cast<std::uint32_t>(rooms_.size()), offsets.take());
    addCameras(layout);
    std::vector<RoomEntry> entries;
    for (unsigned id = 0; id <= last; ++id) {
        entries.push_back(roomEntry(id));
    }
    layout.setRooms(std::move(entries));
    for (Layout::Chunk& record : lampColors(environment_, rooms_, last + 1)) {
        layout.add(record.tag, record.count, std::move(record.data));
    }
    return layout.write();
}

RoomEntry Stage::roomEntry(unsigned id) const {
    RoomEntry out{{}, environment_.reverb, environment_.roomFlags};
    const auto load = [&](unsigned room) {
        out.loads.push_back(static_cast<std::uint8_t>(kRoomListed | room));
    };
    const auto found = std::ranges::find(rooms_, id, &Room::id);
    if (found == rooms_.end()) {
        load(rooms_.front().id());
        return out;
    }
    load(id);
    for (const unsigned room : found->loadedRooms()) {
        load(room);
    }
    return out;
}

Bytes Stage::roomLayout(const Room& room) const {
    Layout layout;
    Writer settings;
    settings.put<std::uint32_t>(kRoomFlags | std::uint32_t{environment_.grassLight} << 7U |
                                std::uint32_t{environment_.wind} << 18U);
    settings.fill(22);
    settings.put<std::uint8_t>(cameraNumber(settings_.camera));
    settings.put<std::uint8_t>(kNoSwitch);
    settings.put<std::uint16_t>(kRoomMessage);
    settings.fill(2, 0xFF);
    layout.add("FILI", 1, settings.take());
    layout.add("LBNK", kLayers, Bytes(kLayers * 3, 0xFF));
    addCameras(layout);
    const auto add = [&](std::string_view tag, std::size_t count, Bytes records) {
        if (count > 0) {
            layout.add(tag, static_cast<std::uint32_t>(count), std::move(records));
        }
    };
    add("PLYR", room.spawns().size(), packSpawns(room));
    add("ACTR", room.actors().size(), packActors(room));
    add("SCLS", exits_.size(), packExits(exits_));
    addLamps(layout, environment_, room.lamps());
    return layout.write();
}

Bytes Stage::roomArchive(const Room& room) const {
    Archive archive(std::format("r{:02d}_00", room.id()));
    const auto add = [&](const std::string& name, Bytes data) {
        archive.add(folderFor(name), name, std::move(data));
    };
    for (unsigned slot = 0; slot < kModelSlots; ++slot) {
        const Model& model = room.models()[slot].model();
        if (!model.meshes.empty()) {
            const Model named = withMoveNames(model);
            add(modelFile(slot), named.write());
            addTextureList(archive, modelFile(slot), named,
                           std::format("{}/{}", name_, archive.root()));
            if (hasMoves(named)) {
                add(clockFile(slot), movesOf(named).write());
            }
        }
    }
    for (const auto& [name, data] : room.animations()) {
        add(name, data);
    }
    const bool isTwin = room.id() != room.home();
    if (!isTwin || !room.collision().triangles.empty()) {
        add("room.kcl", room.collision().writeKcl());
        add("room.plc", room.collision().surfaces.write(room.home()));
    }
    if (!room.probes().probes.empty()) {
        archive.add("dat", std::string(kProbesFile), room.probes().write());
    }
    add("room.dzr", roomLayout(room));
    return archive.write();
}

std::map<std::string, Bytes> Stage::build() const {
    if (rooms_.empty()) {
        fail("stage {} has no rooms", name_);
    }
    std::map<std::string, Bytes> out;
    std::vector<TwinRoom> twins;
    unsigned next = std::ranges::max(rooms_, {}, &Room::id).id() + 1;
    for (const Room& room : rooms_) {
        const Room burning = room.withFlames();
        out.emplace(roomFile(room.id()), roomArchive(burning));
        for (const Room& twin : burning.twins(next)) {
            out.emplace(roomFile(twin.id()), roomArchive(twin));
            twins.push_back({twin.id(), twin.home()});
            ++next;
        }
    }
    if (next > kMaxRooms) {
        fail("stage {} has more to draw than {} rooms can hold", name_, kMaxRooms);
    }
    Archive stage("stg_00");
    stage.add("dzs", "stage.dzs", addTwinRooms(stageLayout(), twins));
    stage.add("dat", "pol_sound.dat", footsteps_);
    for (const auto& [folder, files] : environment_.files) {
        for (const auto& [name, data] : files) {
            stage.add(folder, name, data);
        }
    }
    out.emplace(kStageFile, stage.write());
    return out;
}

}  // namespace stagekit
