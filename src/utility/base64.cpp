#include "stagekit/utility/base64.hpp"

#include "stagekit/utility/error.hpp"

namespace stagekit {

Bytes decodeBase64(std::string_view text) {
    constexpr std::string_view kLetters =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    Bytes out;
    std::uint32_t bits = 0;
    unsigned count = 0;
    for (const char letter : text) {
        if (letter == '=') {
            break;
        }
        const std::size_t value = kLetters.find(letter);
        if (value == std::string_view::npos) {
            fail("a file has damaged embedded data");
        }
        bits = bits << 6U | static_cast<std::uint32_t>(value);
        count += 6;
        if (count >= 8) {
            count -= 8;
            out.push_back(static_cast<std::uint8_t>(bits >> count));
        }
    }
    return out;
}

}  // namespace stagekit
