#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>

#include "stagekit/import/creature.hpp"

namespace stagekit {

[[nodiscard]] std::string creatureArchive(const std::filesystem::path& folder,
                                          std::string_view model);
[[nodiscard]] std::map<std::string, Bytes> creatureFiles(const std::string& archive,
                                                         const Creature& creature);

[[nodiscard]] bool hasCreature(const std::map<std::string, Bytes>& files,
                               const std::string& archive);
[[nodiscard]] std::string creatureVersion(const std::map<std::string, Bytes>& files,
                                          const std::string& archive);

}  // namespace stagekit
