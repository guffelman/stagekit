#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace stagekit {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
    std::filesystem::path folder;
    std::filesystem::path output;
    std::map<std::string, std::string> environment;
};

class Process {
public:
    explicit Process(const Command& command);
    ~Process();
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    [[nodiscard]] long id() const;
    [[nodiscard]] std::optional<int> exitCode();
    int wait();
    void stop();

private:
    struct State;
    std::unique_ptr<State> state_;
};

int run(const Command& command);

void stopChildrenOnExit();

[[nodiscard]] std::filesystem::path programFolder();

}  // namespace stagekit
