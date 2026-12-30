#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>

#include "stagekit/framework/crash.hpp"
#include "stagekit/game/settings.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit::play {

class GameHome {
public:
    explicit GameHome(const std::filesystem::path& root);

    [[nodiscard]] std::filesystem::path mods() const { return data_ / "mods"; }
    void install(const std::filesystem::path& mod) const;
    void configure(const GameSettings& settings) const;
    [[nodiscard]] std::unique_ptr<Process> start(
        const std::filesystem::path& disc, const std::filesystem::path& log,
        const std::map<std::string, std::string>& environment = {}) const;
    [[nodiscard]] std::optional<Crash> findCrash(std::filesystem::file_time_type since) const;
    void makeUnattended() const;
    [[nodiscard]] static std::map<std::string, std::string> quietEnvironment();

private:
    std::filesystem::path root_;
    std::filesystem::path data_;
};

[[nodiscard]] std::filesystem::path gameProgram();

}  // namespace stagekit::play
