#include "stagekit/utility/base64.hpp"

#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

constexpr std::string_view kLetters =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

}  // namespace

std::string encodeBase64(ByteView data) {
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    for (std::size_t at = 0; at < data.size(); at += 3) {
        const auto byte = [&](std::size_t next) {
            return at + next < data.size() ? std::uint32_t{data[at + next]} : 0U;
        };
        const std::uint32_t bits = byte(0) << 16U | byte(1) << 8U | byte(2);
        for (unsigned letter = 0; letter < 4; ++letter) {
            const bool isFilled = at + letter <= data.size();
            out += isFilled ? kLetters[bits >> (18U - 6U * letter) & 0x3FU] : '=';
        }
    }
    return out;
}

Bytes decodeBase64(std::string_view text) {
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
