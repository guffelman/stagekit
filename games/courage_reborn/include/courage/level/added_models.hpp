#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "courage/level/custom_stage.hpp"
#include "courage/stage/room.hpp"

namespace stagekit::level {

struct AddedModels {
    std::map<unsigned, Room> rooms;
    CustomModels models;
    std::vector<std::string> problems;
    std::set<std::string> notes;
    FileTimes times;
};

using RoomNumbers = std::vector<std::optional<unsigned>>;

[[nodiscard]] RoomNumbers roomNumbers(const Scene& scene);
[[nodiscard]] AddedModels buildAdded(const std::filesystem::path& folder,
                                     const std::vector<Object>& objects, const RoomNumbers& rooms,
                                     ModelCache& cache);
void addRooms(const AddedModels& added, const Scene& scene, std::map<std::string, Bytes>& files);

}  // namespace stagekit::level
