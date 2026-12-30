#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "stagekit/framework/crash.hpp"
#include "stagekit/framework/log_line.hpp"

namespace stagekit {

class IGameLog {
public:
    virtual ~IGameLog() = default;

    [[nodiscard]] virtual LogLine readLogLine(std::string_view line) const = 0;
    [[nodiscard]] virtual std::optional<std::string> findProblem(std::string_view line) const = 0;
    [[nodiscard]] virtual bool isArrival(std::string_view) const { return false; }
    [[nodiscard]] virtual std::optional<Crash> findCrash(
        const std::filesystem::path& home, std::filesystem::file_time_type since) const = 0;
    [[nodiscard]] virtual std::string explainCrash(const Crash& crash,
                                                   const Doing& doing) const = 0;
};

}  // namespace stagekit
