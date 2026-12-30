#pragma once

#include "stagekit/plugin/game_log.hpp"

namespace stagekit::courage {

class Log final : public IGameLog {
public:
    [[nodiscard]] LogLine readLogLine(std::string_view line) const override;
    [[nodiscard]] std::optional<std::string> findProblem(std::string_view line) const override;
    [[nodiscard]] std::optional<Crash> findCrash(
        const std::filesystem::path& home, std::filesystem::file_time_type since) const override;
    [[nodiscard]] std::string explainCrash(const Crash& crash, const Doing& doing) const override;
};

}  // namespace stagekit::courage
