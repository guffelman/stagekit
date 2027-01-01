#include "play/ingame.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <numbers>
#include <sstream>

#include "courage/embedded.hpp"
#include "play/probe.hpp"
#include "play/trips.hpp"
#include "stagekit/framework/start_place.hpp"
#include "stagekit/play/window.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::play {
namespace {

constexpr float kTolerance = 60;

std::string luaTrip(const Trip& trip) {
    std::string text = std::format("{{ stage = \"{}\", room = {}, spawn = {}", trip.stage,
                                   trip.room, trip.spawn.id);
    if (trip.exit) {
        text += ", exit = " + luaPoint(trip.exit->position);
        if (trip.exit->approach) {
            const Vec3 direction = trip.exit->position - *trip.exit->approach;
            const float yaw =
                std::atan2(direction.x, direction.z) * 32768 / std::numbers::pi_v<float>;
            text += std::format(", from = {}, yaw = {}", luaPoint(*trip.exit->approach),
                                std::clamp(std::lround(yaw), -32768L, 32767L));
        }
    }
    return text + " }";
}

std::string probeScript(const std::vector<Trip>& trips, int hour) {
    std::string list;
    for (const Trip& trip : trips) {
        list += luaTrip(trip) + ", ";
    }
    std::string script(courage::embedded::kProbeScript);
    replaceAll(script, "@trips@", "{ " + list + "}");
    replaceAll(script, "@clock@", std::format("{}", hour * kDegreesPerHour));
    return script;
}

class TripChecker {
public:
    explicit TripChecker(const std::vector<Trip>& trips) : trips_(trips) {}

    [[nodiscard]] std::string checkSpawn(std::istringstream& words) const {
        const Trip& trip = readTrip(words);
        const std::string where = std::format("room {} spawn {}", trip.room, trip.spawn.id);
        if (trip.original) {
            return checkArrival(where, words, trip.stage, trip.room, std::nullopt);
        }
        const std::string line =
            checkArrival(where, words, trip.stage, trip.room, trip.spawn.position);
        unsigned actualSound = 0;
        words >> actualSound;
        if (trip.sound && actualSound != *trip.sound) {
            fail("{}: expected footstep sound {}, the game uses {}", where, *trip.sound,
                 actualSound);
        }
        return line + std::format(", footstep sound {}", actualSound);
    }

    [[nodiscard]] std::string checkExit(std::istringstream& words) const {
        const Trip& trip = readTrip(words);
        if (!trip.exit) {
            fail("room {}: Link left without an exit", trip.room);
        }
        const Exit& exit = trip.exit->exit;
        std::optional<Vec3> expected;
        for (const Trip& other : trips_) {
            if (exit.stage == other.stage && !other.original && other.room == exit.room &&
                other.spawn.id == exit.spawn) {
                expected = other.spawn.position;
            }
        }
        const std::string way = trip.exit->approach ? "walked out of" : "was put on the exit of";
        return checkArrival(std::format("Link {} {} room {}", way, trip.stage, trip.room), words,
                            exit.stage, exit.room, expected);
    }

private:
    [[nodiscard]] const Trip& readTrip(std::istringstream& words) const {
        std::size_t number = 0;
        words >> number;
        return trips_.at(number - 1);
    }

    [[nodiscard]] static std::string checkArrival(const std::string& where,
                                                  std::istringstream& words,
                                                  const std::string& stage, unsigned room,
                                                  const std::optional<Vec3>& expected) {
        std::string actualStage;
        unsigned actualRoom = 0;
        Vec3 at;
        words >> actualStage >> actualRoom >> at.x >> at.y >> at.z;
        if (!words || actualStage != stage || actualRoom != room) {
            fail("{}: expected {} room {}, found {} room {}", where, stage, room, actualStage,
                 actualRoom);
        }
        if (expected) {
            const Vec3 gap = at - *expected;
            if (std::max({std::abs(gap.x), std::abs(gap.y), std::abs(gap.z)}) > kTolerance) {
                fail("{}: expected Link at {:.0f} {:.0f} {:.0f}, found {:.0f} {:.0f} {:.0f}", where,
                     expected->x, expected->y, expected->z, at.x, at.y, at.z);
            }
        }
        return std::format("{}: standing in {} room {} at {:.0f} {:.0f} {:.0f}", where, stage, room,
                           at.x, at.y, at.z);
    }

    const std::vector<Trip>& trips_;
};

int runTrips(GameLog& log, const TripChecker& checker, Process& game,
             const std::filesystem::path& shots) {
    int passed = 0;
    for (;;) {
        std::istringstream words(log.nextReport());
        std::string kind;
        words >> kind;
        if (kind == "done") {
            return passed;
        }
        if (kind == "stand" || kind == "leave") {
            const std::string result =
                kind == "stand" ? checker.checkSpawn(words) : checker.checkExit(words);
            std::cout << result << std::endl;
            ++passed;
            if (!shots.empty()) {
                captureWindow(game.id(), shots / std::format("{:02d}_{}.png", passed, kind));
            }
        }
    }
}

}  // namespace

void testInGame(const std::vector<std::filesystem::path>& mods, const TestOptions& options) {
    const TripPlan plan = planTrips(mods, options.disc);
    for (const std::string& room : plan.skippedRooms) {
        std::cout << room << " has no spawn and is not visited\n";
    }
    const std::vector<Trip>& trips = plan.trips;
    const std::filesystem::path path = cacheFolder() / "runs/test.log";
    const auto game = startProbe(mods, probeScript(trips, options.hour), options.disc, path);
    GameLog log(path, *game, options.timeout);
    const int passed = runTrips(log, TripChecker(trips), *game, options.shotFolder);
    std::cout << passed << " checks passed in the game\n";
    const auto unreachable = std::ranges::count_if(
        trips, [](const Trip& trip) { return trip.exit && !trip.exit->approach; });
    if (unreachable > 0) {
        fail("{} exits work, but have no clear floor to walk to them on", unreachable);
    }
}

}  // namespace stagekit::play
