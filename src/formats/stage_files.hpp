#pragma once

#include <format>
#include <string>
#include <string_view>

namespace stagekit {

inline constexpr std::string_view kModStages = "assets/overrides/res/Stage";
inline constexpr std::string_view kStageFile = "Stg_00.arc";

[[nodiscard]] inline std::string roomFile(unsigned room) {
    return std::format("R{:02d}_00.arc", room);
}

}  // namespace stagekit
