#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "stagekit/stage/stage.hpp"

namespace stagekit {

inline constexpr std::string_view kHostVersion = "0.4.2";
inline constexpr std::string_view kEngineVersion = "1.0.0";

struct ModInfo {
    std::string id;
    std::string name;
    std::string description;
    std::string version = "0.1.0";
    std::string author;
    bool operator==(const ModInfo&) const = default;
};

[[nodiscard]] std::string modJson(const ModInfo& mod);
void writeMod(const ModInfo& mod, const Stage& stage, const std::filesystem::path& folder);

}  // namespace stagekit
