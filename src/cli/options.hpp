#pragma once

#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace stagekit::cli {

[[nodiscard]] std::optional<int> readNumber(std::string_view text);

class Options {
public:
    Options(const std::vector<std::string>& arguments,
            std::initializer_list<std::string_view> names);

    [[nodiscard]] const std::vector<std::string>& positional() const { return positional_; }
    [[nodiscard]] std::string text(std::string_view name, std::string fallback = {}) const;
    [[nodiscard]] int number(std::string_view name, int fallback) const;

private:
    std::vector<std::string> positional_;
    std::map<std::string, std::string, std::less<>> named_;
};

struct Command {
    std::string_view name;
    std::string_view arguments;
    std::string_view help;
    std::size_t minArguments;
    int (*run)(const std::vector<std::string>& arguments);
};

[[nodiscard]] std::vector<Command> discCommands();
[[nodiscard]] std::vector<Command> projectCommands();
[[nodiscard]] std::vector<Command> gameCommands();

[[nodiscard]] std::string buildProject(const std::string& source, const Options& options);

}  // namespace stagekit::cli
