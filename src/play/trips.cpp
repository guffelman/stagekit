#include "play/trips.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <set>

#include "formats/stage_files.hpp"
#include "stage/bvh.hpp"
#include "stagekit/game/game_data.hpp"
#include "stagekit/stage/check.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::play {
namespace {

constexpr float kStep = 40;
constexpr float kMaxRise = 30;
constexpr float kHeadHeight = 100;
constexpr float kWaistHeight = 60;
constexpr float kOverlap = 0.01F;
constexpr float kExitBoxHalf = 75;
constexpr const char* kExitBox = "scnChg";
constexpr int kDirections = 24;
constexpr std::array<float, 3> kDistances{400, 550, 250};

struct ExitBox {
    Matrix inverse;
    Vec3 half;

    [[nodiscard]] bool contains(const Vec3& point) const {
        const Vec3 local = inverse.point(point);
        return std::abs(local.x) < half.x && std::abs(local.z) < half.z && local.y > -half.y &&
               local.y < 2 * half.y;
    }
};

class RoomScan {
public:
    RoomScan(unsigned id, const Archive& archive, ByteView layoutData, ByteView sounds)
        : id_(id),
          collision_(Collision::readKcl(archive.get("room.kcl"), archive.get("room.plc"))),
          sounds_(sounds) {
        for (const Triangle& triangle : collision_.triangles) {
            const auto& [a, b, c] = triangle.corners;
            solid_.add(RayTriangle::from(a, b, c));
        }
        solid_.build();
        const Layout layout = Layout::read(layoutData);
        readSpawns(layout);
        readFloorExits(layout);
        readExitBoxes(layout);
    }

    [[nodiscard]] std::vector<Trip> trips() const {
        std::vector<Trip> out;
        if (spawns_.empty()) {
            return out;
        }
        for (std::size_t index = 0; index < std::max(spawns_.size(), exits_.size()); ++index) {
            Trip trip;
            trip.room = id_;
            trip.spawn = spawns_[index % spawns_.size()];
            trip.sound = soundAt(trip.spawn.position);
            if (index < exits_.size()) {
                trip.exit = exits_[index];
                trip.exit->approach = approach(*trip.exit, trip.spawn.position);
            }
            out.push_back(std::move(trip));
        }
        return out;
    }

private:
    [[nodiscard]] static float footprint(const Triangle& triangle) {
        return triangle.area() * triangle.normal().y;
    }

    [[nodiscard]] unsigned exitOf(std::uint16_t surface) const {
        return collision_.surfaces.rows.at(surface).exit();
    }

    void readSpawns(const Layout& layout) {
        const Layout::Chunk* const chunk = layout.find("PLYR");
        if (chunk == nullptr) {
            return;
        }
        for (std::size_t index = 0; index < chunk->count; ++index) {
            const ActorRecord link = ActorRecord::read(chunk->record(index, kActorSize));
            spawns_.push_back({static_cast<unsigned>(link.angle[2]) & 0xFFU, link.position});
        }
    }

    void readFloorExits(const Layout& layout) {
        const Layout::Chunk* const chunk = layout.find("SCLS");
        if (chunk == nullptr) {
            return;
        }
        for (unsigned index = 0; index < chunk->count; ++index) {
            const Triangle* const floor = largestFloor(index);
            if (floor == nullptr) {
                continue;
            }
            exits_.push_back({destination(*chunk, index), floor->center(), std::nullopt});
        }
    }

    void readExitBoxes(const Layout& layout) {
        const Layout::Chunk* const rows = layout.find("SCLS");
        const Layout::Chunk* const boxes = layout.find("SCOB");
        if (rows == nullptr || boxes == nullptr) {
            return;
        }
        for (std::size_t index = 0; index < boxes->count; ++index) {
            const ByteView record = boxes->record(index, kScaledActorSize);
            const ActorRecord actor = ActorRecord::read(record);
            const unsigned row = actor.params & 0xFFU;
            if (actor.name != kExitBox || row >= rows->count) {
                continue;
            }
            const Vec3 half = readScale(record) * kExitBoxHalf;
            const float turn = static_cast<float>(actor.angle[1]) * kDegreesPerUnit;
            const auto floor = collision_.ground(actor.position + Vec3{0, 2 * half.y, 0});
            if (!floor) {
                fail("room {}: the exit to {} has no floor under it", id_,
                     destination(*rows, row).stage);
            }
            const Vec3 middle{actor.position.x, floor->height, actor.position.z};
            boxes_.push_back({Placement{actor.position, {0, turn, 0}}.matrix().inverse(), half});
            exits_.push_back({destination(*rows, row), middle, std::nullopt});
        }
    }

    [[nodiscard]] static Exit destination(const Layout::Chunk& rows, std::size_t row) {
        const ExitRecord entry =
            ExitRecord::read(Reader(rows.data).slice(row * kExitSize, kExitSize));
        return {entry.stage, entry.room, entry.spawn, entry.layer};
    }

    [[nodiscard]] const Triangle* largestFloor(unsigned exit) const {
        const Triangle* best = nullptr;
        for (const Triangle& triangle : collision_.triangles) {
            if (exitOf(triangle.surface) == exit && triangle.normal().y > kMinFloorNormal &&
                (best == nullptr || footprint(triangle) > footprint(*best))) {
                best = &triangle;
            }
        }
        return best;
    }

    [[nodiscard]] std::optional<unsigned> soundAt(const Vec3& position) const {
        const auto hit = collision_.ground(position + Vec3{0, kHeadHeight, 0});
        if (!hit) {
            return std::nullopt;
        }
        const std::uint32_t code = collision_.surfaces.rows.at(hit->surface).codes[1];
        return sounds_.at<std::uint8_t>((code >> 12U & 0xFU) * kFootstepVariants +
                                        (code >> 16U & 0x7U));
    }

    [[nodiscard]] std::optional<Vec3> approach(const TripExit& exit, const Vec3& from) const {
        const float toward = std::atan2(from.x - exit.position.x, from.z - exit.position.z);
        for (const float distance : kDistances) {
            for (int step = 0; step < kDirections; ++step) {
                const int side = step % 2 == 0 ? step / 2 : -(step + 1) / 2;
                const float angle =
                    toward + static_cast<float>(side) * 2 * std::numbers::pi_v<float> / kDirections;
                const Vec3 direction{std::sin(angle), 0, std::cos(angle)};
                if (const auto start = walkBack(exit.position, direction, distance)) {
                    return start;
                }
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] std::optional<Vec3> walkBack(const Vec3& exit, const Vec3& direction,
                                               float distance) const {
        Vec3 here = exit;
        for (float walked = kStep; walked <= distance; walked += kStep) {
            const Vec3 next = exit + direction * walked;
            const auto hit = collision_.ground({next.x, here.y + kHeadHeight, next.z});
            if (!hit || std::abs(hit->height - here.y) > kMaxRise ||
                isBlocked(here + Vec3{0, kWaistHeight, 0},
                          {next.x, hit->height + kWaistHeight, next.z})) {
                return std::nullopt;
            }
            here = {next.x, hit->height, next.z};
        }
        const auto floor = collision_.ground(here + Vec3{0, kHeadHeight, 0});
        const bool leaves =
            !floor || exitOf(floor->surface) != kNoExit ||
            std::ranges::any_of(boxes_, [&](const ExitBox& box) { return box.contains(here); });
        return leaves ? std::nullopt : std::optional(here);
    }

    [[nodiscard]] bool isBlocked(const Vec3& from, const Vec3& to) const {
        const Vec3 step = to - from;
        return solid_.visibility(from - step * kOverlap, step, 1 + 2 * kOverlap) == 0;
    }

    unsigned id_;
    Collision collision_;
    Bvh solid_;
    Reader sounds_;
    std::vector<Spawn> spawns_;
    std::vector<TripExit> exits_;
    std::vector<ExitBox> boxes_;
};

void addOwnStage(const std::filesystem::path& stage, TripPlan& plan) {
    const Archive common = Archive::read(readFile(stage / kStageFile));
    const Bytes& sounds = common.get("pol_sound.dat");
    const std::string name = stage.filename().string();
    for (unsigned id = 0; id < kMaxRooms; ++id) {
        const std::filesystem::path path = stage / roomFile(id);
        if (!std::filesystem::is_regular_file(path)) {
            continue;
        }
        const Archive room = Archive::read(readFile(path));
        auto trips = RoomScan(id, room, room.get("room.dzr"), sounds).trips();
        if (trips.empty()) {
            plan.skippedRooms.push_back(std::format("{} room {}", name, id));
        }
        for (Trip& trip : trips) {
            trip.stage = name;
            plan.trips.push_back(std::move(trip));
        }
    }
}

void addOriginalStage(Disc& disc, const std::filesystem::path& edits,
                      const std::set<std::string>& own, TripPlan& plan) {
    const std::string name = edits.filename().string();
    const Archive common = disc.archive(stageArchive(name));
    for (unsigned id = 0; id < kMaxRooms; ++id) {
        const std::filesystem::path layout = edits / roomFile(id) / "dzr/room.dzr";
        if (!std::filesystem::is_regular_file(layout)) {
            continue;
        }
        const Archive room = disc.archive(roomArchive(name, id));
        for (Trip& trip :
             RoomScan(id, room, readFile(layout), common.get("pol_sound.dat")).trips()) {
            if (trip.exit && own.contains(trip.exit->exit.stage)) {
                trip.stage = name;
                trip.original = true;
                plan.trips.push_back(std::move(trip));
            }
        }
    }
}

}  // namespace

TripPlan planTrips(const std::vector<std::filesystem::path>& mods,
                   const std::filesystem::path& disc) {
    std::set<std::string> own;
    std::vector<std::filesystem::path> edits;
    TripPlan out;
    for (const std::filesystem::path& mod : mods) {
        for (const auto& stage : std::filesystem::directory_iterator(mod / kModStages)) {
            if (std::filesystem::is_regular_file(stage.path() / kStageFile)) {
                own.insert(checkMod(mod).stage.filename().string());
                addOwnStage(stage.path(), out);
            } else {
                edits.push_back(stage.path());
            }
        }
    }
    if (!edits.empty()) {
        if (disc.empty()) {
            fail("pass --disc to test the way into {}", edits.front().filename().string());
        }
        Disc game(disc);
        for (const std::filesystem::path& stage : edits) {
            addOriginalStage(game, stage, own, out);
        }
    }
    if (out.trips.empty()) {
        fail("no room has a spawn, so there is nothing to test");
    }
    return out;
}

}  // namespace stagekit::play
