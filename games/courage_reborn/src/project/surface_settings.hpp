#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "courage/project/project.hpp"
#include "project/toml_table.hpp"

namespace stagekit::project {

[[nodiscard]] Surface readSurface(const Table& table, const std::map<std::string, unsigned>& exits);
[[nodiscard]] std::optional<Footstep> readFootstep(const Table& table,
                                                   const std::vector<Footstep>& known);

}  // namespace stagekit::project
