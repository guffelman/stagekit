#include "import/blender_worker.hpp"

#include <algorithm>
#include <chrono>
#include <nlohmann/json.hpp>
#include <thread>

#include "stagekit/import/blender.hpp"
#include "stagekit/utility/error.hpp"
#include "utility/embedded.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

constexpr auto kPoll = std::chrono::milliseconds(2);
constexpr std::size_t kMaxLogSize = 1500;

std::string endOf(const std::string& text) {
    return text.substr(text.size() - std::min(text.size(), kMaxLogSize));
}

}  // namespace

void BlenderWorker::run(std::string_view script, const fs::path& source, const fs::path& target) {
    const std::lock_guard lock(mutex_);
    if (isStopped_) {
        fail("Blender was stopped");
    }
    if (!process_ || process_->exitCode()) {
        start();
    }
    const nlohmann::json job{{"script", script},
                             {"source", fs::absolute(source).string()},
                             {"target", fs::absolute(target).string()}};
    const fs::path draft = folder_.path() / "job.new";
    writeText(draft, job.dump());
    fs::rename(draft, folder_.path() / "job.json");
    const std::string problem = waitForAnswer();
    if (!problem.empty() || !fs::is_regular_file(target)) {
        fail("Blender could not turn {} into {}\n{}", source.string(), target.filename().string(),
             endOf(problem.empty() ? log() : problem));
    }
}

void BlenderWorker::start() {
    fs::remove(folder_.path() / "job.json");
    fs::remove(folder_.path() / "answer.txt");
    Command command;
    command.program = blenderProgram();
    command.arguments = {"--background",
                         "--factory-startup",
                         "--disable-autoexec",
                         "--python-exit-code",
                         "1",
                         "--python-expr",
                         std::string(embedded::kBlenderWorker),
                         "--",
                         folder_.path().string()};
    command.output = folder_.path() / "log.txt";
    process_.emplace(command);
}

std::string BlenderWorker::waitForAnswer() {
    const fs::path answer = folder_.path() / "answer.txt";
    while (!fs::exists(answer)) {
        if (isStopped_) {
            process_.reset();
            fail("Blender was stopped");
        }
        if (const auto code = process_->exitCode(); code && !fs::exists(answer)) {
            fail("Blender stopped (exit code {})\n{}", *code, endOf(log()));
        }
        std::this_thread::sleep_for(kPoll);
    }
    const std::string out = readText(answer);
    fs::remove(answer);
    return out;
}

std::string BlenderWorker::log() const { return readText(folder_.path() / "log.txt"); }

}  // namespace stagekit
