#pragma once

#include <filesystem>
#include <string_view>

namespace stagekit {

inline constexpr std::string_view kActorListModule = "stagekit_actor_list";

void writeActorList(const std::filesystem::path& mod);

}  // namespace stagekit
