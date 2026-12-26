#pragma once

#include <array>
#include <cstdint>
#include <limits>
#include <nlohmann/json.hpp>
#include <optional>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

template <typename Number>
[[nodiscard]] Number checkedNumber(const nlohmann::json& in,
                                   Number most = std::numeric_limits<Number>::max()) {
    const auto value = in.get<double>();
    if (!(value >= std::numeric_limits<Number>::lowest() && value <= most)) {
        fail("{} is out of range", in.dump());
    }
    return static_cast<Number>(value);
}

[[nodiscard]] nlohmann::json orNull(const std::optional<unsigned>& value);
[[nodiscard]] std::optional<unsigned> readOptional(const nlohmann::json& in);
[[nodiscard]] Vec3 readVec3(const nlohmann::json& in);
[[nodiscard]] std::array<std::int16_t, 3> readAngle(const nlohmann::json& in);
[[nodiscard]] std::uint32_t readParams(const nlohmann::json& in);

}  // namespace stagekit
