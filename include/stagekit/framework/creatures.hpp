#pragma once

#include <map>
#include <string>
#include <string_view>

#include "stagekit/import/creature.hpp"

namespace stagekit {

[[nodiscard]] std::string creatureArchive(std::string_view file);
[[nodiscard]] std::map<std::string, Bytes> creatureFiles(const std::string& archive,
                                                         const Creature& creature);

}  // namespace stagekit
