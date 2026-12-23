#include "play/trips.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "stage/bvh.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::play {
namespace {

constexpr float kStep = 40;
constexpr float kMaxRise = 30;
constexpr float kHeadHeight = 100;
constexpr float kWaistHeight = 60;
constexpr float kOverlap = 0.01F;
constexpr int kDirections = 24;
constexpr std::array<float, 3> kDistances{400, 550, 250};

class RoomScan {
public:
    RoomScan(unsigned id, const Archive& archive, ByteView sounds)
        : id_(id),
          collision_(Collision::readKcl(archive.get("room.kcl"), archive.get("room.plc"))),
          sounds_(sounds) {
        for (const Triangle& triangle : collision_.triangles) {
            const auto& [a, b, c] = triangle.corners;
            solid_.add({a, b - a, c - a});
        }
        solid_.build();
        const Layout layout = Layout::read(archive.get("room.dzr"));
        readSpawns(layout);
        readExits(layout);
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
            const ActorRecord link =
                ActorRecord::read(Reader(chunk->data).slice(index * kActorSize, kActorSize));
            spawns_.push_back({static_cast<unsigned>(link.angle[2]) & 0xFFU, link.position});
        }
    }

    void readExits(const Layout& layout) {
        const Layout::Chunk* const chunk = layout.find("SCLS");
        if (chunk == nullptr) {
            return;
        }
        for (unsigned index = 0; index < chunk->count; ++index) {
            const Triangle* const floor = largestFloor(index);
            if (floor == nullptr) {
                continue;
            }
            const auto& [a, b, c] = floor->corners;
            const Reader entry(Reader(chunk->data).slice(index * kExitSize, kExitSize));
            const Exit exit{entry.text(0, 8), entry.at<std::uint8_t>(9), entry.at<std::uint8_t>(8),
                            entry.at<std::uint8_t>(11) & 0xFU};
            exits_.push_back({exit, (a + b + c) * (1.0F / 3), std::nullopt});
        }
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
        if (!floor || exitOf(floor->surface) != kNoExit) {
            return std::nullopt;
        }
        return here;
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
};

}  // namespace

TripPlan planTrips(const std::filesystem::path& stage) {
    const Archive common = Archive::read(readFile(stage / "Stg_00.arc"));
    const Bytes& sounds = common.get("pol_sound.dat");
    TripPlan out;
    for (unsigned id = 0; id < kMaxRooms; ++id) {
        const std::filesystem::path path = stage / std::format("R{:02d}_00.arc", id);
        if (std::filesystem::is_regular_file(path)) {
            const auto trips = RoomScan(id, Archive::read(readFile(path)), sounds).trips();
            out.trips.insert(out.trips.end(), trips.begin(), trips.end());
            if (trips.empty()) {
                out.skippedRooms.push_back(id);
            }
        }
    }
    if (out.trips.empty()) {
        fail("no room has a spawn, so the stage cannot be tested");
    }
    return out;
}

}  // namespace stagekit::play
