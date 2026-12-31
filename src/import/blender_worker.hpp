#pragma once

#include <atomic>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

#include "stagekit/utility/files.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit {

class BlenderWorker {
public:
    void run(std::string_view script, const std::filesystem::path& source,
             const std::filesystem::path& target);
    void stop() { isStopped_ = true; }

private:
    void start();
    [[nodiscard]] std::string waitForAnswer();
    [[nodiscard]] std::string log() const;

    std::atomic<bool> isStopped_ = false;
    std::mutex mutex_;
    TemporaryFolder folder_;
    std::optional<Process> process_;
};

}  // namespace stagekit
