#pragma once

#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace stagekit {

inline constexpr std::string_view kModStages = "assets/overrides/res/Stage";
inline constexpr std::string_view kStageFile = "Stg_00.arc";

[[nodiscard]] inline std::string roomFile(unsigned room) {
    return std::format("R{:02d}_00.arc", room);
}

[[nodiscard]] std::vector<std::filesystem::path> modStages(const std::filesystem::path& mod);

}  // namespace stagekit
