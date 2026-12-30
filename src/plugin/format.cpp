#include "stagekit/plugin/format.hpp"

#include <charconv>

#include "stagekit/utility/error.hpp"

namespace stagekit {

int numberIn(const OptionValues& options, const std::string& name, int fallback) {
    const auto found = options.find(name);
    if (found == options.end()) {
        return fallback;
    }
    const std::string& text = found->second;
    int out = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
    if (error != std::errc{} || end != text.data() + text.size() || out < 1) {
        fail("{} needs a number above 0", name);
    }
    return out;
}

}  // namespace stagekit
