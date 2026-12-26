#include "stagekit/framework/options.hpp"

#include <algorithm>
#include <cctype>

namespace stagekit {

std::string optionTitle(std::string_view id) {
    std::string out(id.substr(id.find('.') + 1));
    std::ranges::replace(out, '_', ' ');
    out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    return out;
}

Option* findOption(GameOptions& options, std::string_view id) {
    for (OptionGroup& group : options) {
        const auto found = std::ranges::find(group.options, id, &Option::id);
        if (found != group.options.end()) {
            return &*found;
        }
    }
    return nullptr;
}

}  // namespace stagekit
