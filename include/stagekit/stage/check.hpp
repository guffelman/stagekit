#pragma once

#include <filesystem>
#include <map>
#include <string>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

struct StageReport {
    std::size_t rooms = 0;
    std::size_t triangles = 0;
};

struct ModReport : StageReport {
    std::filesystem::path stage;
};

[[nodiscard]] StageReport checkStage(const std::map<std::string, Bytes>& files);
[[nodiscard]] ModReport checkMod(const std::filesystem::path& folder);

}  // namespace stagekit
