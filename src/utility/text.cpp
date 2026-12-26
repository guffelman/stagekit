#include "stagekit/utility/text.hpp"

#include <algorithm>
#include <cctype>
#include <nlohmann/json.hpp>

namespace stagekit {

std::string lower(std::string_view text) {
    std::string out(text);
    std::ranges::transform(out, out.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

std::string jsonText(std::string_view text) {
    using nlohmann::json;
    return json(text).dump(-1, ' ', false, json::error_handler_t::replace);
}

std::uint16_t nameHash(std::string_view name) {
    std::uint16_t hash = 0;
    for (const char letter : name) {
        hash = static_cast<std::uint16_t>(hash * 3 + static_cast<std::uint8_t>(letter));
    }
    return hash;
}

}  // namespace stagekit
