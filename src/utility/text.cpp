#include "utility/text.hpp"

#include <algorithm>
#include <cctype>
#include <format>

namespace stagekit {

std::string lower(std::string_view text) {
    std::string out(text);
    std::ranges::transform(out, out.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

std::string jsonText(std::string_view text) {
    std::string out = "\"";
    for (const char letter : text) {
        const auto code = static_cast<unsigned char>(letter);
        if (letter == '"' || letter == '\\') {
            out += '\\';
            out += letter;
        } else if (code < 0x20 || code > 0x7E) {
            out += std::format("\\u{:04x}", unsigned{code});
        } else {
            out += letter;
        }
    }
    return out + "\"";
}

std::uint16_t nameHash(std::string_view name) {
    std::uint16_t hash = 0;
    for (const char letter : name) {
        hash = static_cast<std::uint16_t>(hash * 3 + static_cast<std::uint8_t>(letter));
    }
    return hash;
}

}  // namespace stagekit
