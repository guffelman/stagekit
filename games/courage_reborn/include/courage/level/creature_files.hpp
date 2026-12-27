#pragma once

#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "courage/level/scene.hpp"
#include "stagekit/framework/mod.hpp"

namespace stagekit::level {

class CreatureCache {
public:
    using Files = std::map<std::string, Bytes>;

    [[nodiscard]] Files load(const std::filesystem::path& folder, const std::string& model);

private:
    struct Entry {
        std::filesystem::file_time_type changed;
        Files files;
    };

    std::mutex mutex_;
    std::map<std::filesystem::path, Entry> entries_;
};

void addCreatures(const std::filesystem::path& folder, const std::vector<Object>& objects,
                  CreatureCache& cache, std::map<std::string, Bytes>& files);
[[nodiscard]] std::vector<PlacedCreature> placedCreatures(const std::filesystem::path& folder,
                                                          const std::vector<Object>& objects);

}  // namespace stagekit::level
