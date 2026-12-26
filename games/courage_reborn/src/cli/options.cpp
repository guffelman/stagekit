#include "cli/options.hpp"

#include <algorithm>
#include <charconv>

#include "stagekit/utility/error.hpp"

namespace stagekit::cli {

Options::Options(const std::vector<std::string>& arguments,
                 std::initializer_list<std::string_view> names) {
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const std::string& argument = arguments[index];
        if (!argument.starts_with("--")) {
            positional_.push_back(argument);
            continue;
        }
        if (std::ranges::find(names, argument) == names.end()) {
            fail("{} is not an option of this command", argument);
        }
        if (index + 1 == arguments.size()) {
            fail("{} needs a value", argument);
        }
        named_[argument] = arguments[index + 1];
        ++index;
    }
}

std::optional<int> readNumber(std::string_view text) {
    int out = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
    return error == std::errc{} && end == text.data() + text.size() ? std::optional(out)
                                                                    : std::nullopt;
}

std::string Options::text(std::string_view name, std::string fallback) const {
    const auto found = named_.find(name);
    return found != named_.end() ? found->second : std::move(fallback);
}

int Options::number(std::string_view name, int fallback) const {
    const std::string value = text(name);
    if (value.empty()) {
        return fallback;
    }
    const std::optional<int> out = readNumber(value);
    if (!out || *out < 1) {
        fail("{} needs a number above 0", name);
    }
    return *out;
}

}  // namespace stagekit::cli
