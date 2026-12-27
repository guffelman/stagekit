#pragma once

#include <chrono>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/utility/math.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit::play {

struct LogEvent {
    std::string text;
    bool isError = false;
};

class GameLog {
public:
    GameLog(std::filesystem::path path, Process& game, int timeout);

    [[nodiscard]] std::string nextReport();
    [[nodiscard]] LogEvent nextEvent();
    void waitUpTo(int seconds);

private:
    std::string nextLine();
    bool readMore();
    void checkCrash() const;

    std::filesystem::path path_;
    Process& game_;
    std::chrono::steady_clock::time_point deadline_;
    std::filesystem::file_time_type started_ = std::filesystem::file_time_type::clock::now();
    std::streamoff offset_ = 0;
    std::string pending_;
};

[[nodiscard]] std::string luaPoint(const Vec3& point);
[[nodiscard]] std::unique_ptr<Process> startProbe(
    const std::vector<std::filesystem::path>& mods, std::string_view script,
    const std::filesystem::path& disc, const std::filesystem::path& log,
    const std::map<std::string, std::string>& modules = {});

}  // namespace stagekit::play
