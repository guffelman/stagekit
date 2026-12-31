#pragma once

#include <nlohmann/json.hpp>
#include <string_view>

namespace stagekit {

enum class DamagedJson { Throws, IsDiscarded };

[[nodiscard]] nlohmann::json parseJson(std::string_view text,
                                       DamagedJson damaged = DamagedJson::Throws);

}  // namespace stagekit
