#include "stagekit/utility/json_text.hpp"

#include <algorithm>
#include <cstddef>

namespace stagekit {
namespace {

using nlohmann::json;

constexpr std::size_t kDeepest = 200;

std::size_t depthOf(std::string_view text) {
    std::size_t depth = 0;
    std::size_t deepest = 0;
    bool isText = false;
    for (std::size_t at = 0; at < text.size(); ++at) {
        const char letter = text[at];
        if (letter == '"') {
            isText = !isText;
        } else if (isText) {
            at += letter == '\\' ? 1 : 0;
        } else if (letter == '[' || letter == '{') {
            deepest = std::max(deepest, ++depth);
        } else if ((letter == ']' || letter == '}') && depth > 0) {
            --depth;
        }
    }
    return deepest;
}

}  // namespace

json parseJson(std::string_view text, DamagedJson damaged) {
    const bool throws = damaged == DamagedJson::Throws;
    if (depthOf(text) > kDeepest) {
        if (throws) {
            throw json::parse_error::create(101, 0, "it is nested too deeply", nullptr);
        }
        return json::value_t::discarded;
    }
    return json::parse(text, nullptr, throws);
}

}  // namespace stagekit
