#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/stage/stage.hpp"

namespace stagekit::play {

struct TripExit {
    Exit exit;
    Vec3 position;
    std::optional<Vec3> approach;
};

struct Trip {
    std::string stage;
    bool original = false;
    unsigned room = 0;
    Spawn spawn;
    std::optional<unsigned> sound;
    std::optional<TripExit> exit;
};

struct TripPlan {
    std::vector<Trip> trips;
    std::vector<std::string> skippedRooms;
};

[[nodiscard]] TripPlan planTrips(const std::vector<std::filesystem::path>& mods,
                                 const std::filesystem::path& disc = {});

}  // namespace stagekit::play
