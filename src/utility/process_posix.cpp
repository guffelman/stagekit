#include <fcntl.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <sstream>
#include <thread>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/process.hpp"

extern char** environ;

namespace stagekit {
namespace {

constexpr int kCannotStart = 127;
constexpr auto kStopTimeout = std::chrono::seconds(10);
constexpr auto kPoll = std::chrono::milliseconds(50);

std::vector<char*> toArgv(std::vector<std::string>& texts) {
    std::vector<char*> out;
    for (std::string& text : texts) {
        out.push_back(text.data());
    }
    out.push_back(nullptr);
    return out;
}

std::vector<std::string> makeEnvironment(const std::map<std::string, std::string>& changes) {
    std::vector<std::string> out;
    for (char** entry = environ; *entry != nullptr; ++entry) {
        const std::string text(*entry);
        if (!changes.contains(text.substr(0, text.find('=')))) {
            out.push_back(text);
        }
    }
    for (const auto& [name, value] : changes) {
        out.push_back(name + "=" + value);
    }
    return out;
}

std::string searchFolders(const std::map<std::string, std::string>& changes) {
    if (const auto changed = changes.find("PATH"); changed != changes.end()) {
        return changed->second;
    }
    const char* inherited = std::getenv("PATH");
    return inherited != nullptr ? inherited : "";
}

std::string programPath(const Command& command) {
    if (command.program.find('/') != std::string::npos) {
        return command.program;
    }
    std::istringstream folders(searchFolders(command.environment));
    for (std::string folder; std::getline(folders, folder, ':');) {
        const std::string candidate = folder + "/" + command.program;
        if (access(candidate.c_str(), X_OK) == 0) {
            return candidate;
        }
    }
    fail("{} is not installed", command.program);
}

std::array<std::atomic<pid_t>, 16> s_children{};

void replaceChild(pid_t from, pid_t to) {
    for (std::atomic<pid_t>& child : s_children) {
        pid_t expected = from;
        if (child.compare_exchange_strong(expected, to)) {
            return;
        }
    }
}

void forwardSignal(int signal) {
    for (const std::atomic<pid_t>& child : s_children) {
        if (const pid_t id = child.load(); id != 0) {
            kill(id, SIGTERM);
        }
    }
    std::signal(signal, SIG_DFL);
    raise(signal);
}

int toExitCode(int status) {
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

}  // namespace

struct Process::State {
    pid_t pid = 0;
    std::optional<int> code;
};

Process::Process(const Command& command) : state_(std::make_unique<State>()) {
    const std::string program = programPath(command);
    std::vector<std::string> arguments{command.program};
    arguments.insert(arguments.end(), command.arguments.begin(), command.arguments.end());
    std::vector<std::string> environment = makeEnvironment(command.environment);
    const std::vector<char*> argumentList = toArgv(arguments);
    const std::vector<char*> environmentList = toArgv(environment);
    int log = -1;
    if (!command.output.empty()) {
        log = open(command.output.c_str(), O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0644);
        if (log < 0) {
            fail("cannot write {}", command.output.string());
        }
    }
    const pid_t child = fork();
    if (child == 0) {
        if (log >= 0) {
            dup2(log, STDOUT_FILENO);
            dup2(log, STDERR_FILENO);
        }
        if (command.folder.empty() || chdir(command.folder.c_str()) == 0) {
            execve(program.c_str(), argumentList.data(), environmentList.data());
        }
        _exit(kCannotStart);
    }
    const int error = errno;
    if (log >= 0) {
        close(log);
    }
    if (child < 0) {
        fail("cannot start {}: {}", command.program, std::strerror(error));
    }
    state_->pid = child;
    replaceChild(0, child);
}

Process::~Process() { stop(); }

long Process::id() const { return state_->pid; }

std::optional<int> Process::exitCode() {
    int status = 0;
    if (!state_->code && waitpid(state_->pid, &status, WNOHANG) == state_->pid) {
        state_->code = toExitCode(status);
        replaceChild(state_->pid, 0);
    }
    return state_->code;
}

int Process::wait() {
    int status = 0;
    while (!state_->code) {
        if (waitpid(state_->pid, &status, 0) == state_->pid) {
            state_->code = toExitCode(status);
            replaceChild(state_->pid, 0);
        } else if (errno != EINTR) {
            fail("lost track of process {}", state_->pid);
        }
    }
    return *state_->code;
}

void Process::stop() {
    if (exitCode()) {
        return;
    }
    kill(state_->pid, SIGTERM);
    const auto deadline = std::chrono::steady_clock::now() + kStopTimeout;
    while (!exitCode() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(kPoll);
    }
    if (!exitCode()) {
        kill(state_->pid, SIGKILL);
        wait();
    }
}

int run(const Command& command) { return Process(command).wait(); }

void stopChildrenOnExit() {
    for (const int signal : {SIGINT, SIGTERM, SIGHUP}) {
        struct sigaction current{};
        sigaction(signal, nullptr, &current);
        if (current.sa_handler != SIG_IGN) {
            std::signal(signal, forwardSignal);
        }
    }
}

std::filesystem::path programFolder() {
#ifdef __APPLE__
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string path(size, '\0');
    _NSGetExecutablePath(path.data(), &size);
    return std::filesystem::canonical(path.c_str()).parent_path();
#else
    return std::filesystem::canonical("/proc/self/exe").parent_path();
#endif
}

}  // namespace stagekit
