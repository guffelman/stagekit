#include "stagekit/utility/json_numbers.hpp"

#include <charconv>
#include <string>

namespace stagekit {

using nlohmann::json;

Vec3 readVec3(const nlohmann::json& in) {
    return {checkedNumber<float>(in.at(0)), checkedNumber<float>(in.at(1)),
            checkedNumber<float>(in.at(2))};
}

std::array<std::int16_t, 3> readAngle(const nlohmann::json& in) {
    return {checkedNumber<std::int16_t>(in.at(0)), checkedNumber<std::int16_t>(in.at(1)),
            checkedNumber<std::int16_t>(in.at(2))};
}

std::uint32_t readParams(const nlohmann::json& in) {
    const auto text = in.get<std::string>();
    std::uint32_t value = 0;
    const char* const end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, value, 16);
    if (text.empty() || stop != end || error != std::errc()) {
        fail("\"{}\" is not a value of up to eight hex digits", text);
    }
    return value;
}

json orNull(const std::optional<unsigned>& value) { return value ? json(*value) : json(nullptr); }

std::optional<unsigned> readOptional(const json& in) {
    return in.is_null() ? std::nullopt : std::optional(checkedNumber<unsigned>(in));
}

}  // namespace stagekit
