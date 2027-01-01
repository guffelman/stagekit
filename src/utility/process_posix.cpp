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
constexpr const char* kOwnGroup = "STAGEKIT_OWN_GROUP";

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
        if (name != kOwnGroup) {
            out.push_back(name + "=" + value);
        }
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
            kill(id, id < 0 ? SIGKILL : SIGTERM);
        }
    }
    std::signal(signal, SIG_DFL);
    raise(signal);
}

}  // namespace

struct Process::State {
    pid_t pid = 0;
    std::optional<int> code;
    bool leadsGroup = false;

    [[nodiscard]] pid_t target() const { return leadsGroup ? -pid : pid; }

    [[nodiscard]] bool findEnd(int options) {
        siginfo_t info{};
        const int keep = leadsGroup ? WNOWAIT : 0;
        if (waitid(P_PID, static_cast<id_t>(pid), &info, WEXITED | options | keep) != 0 ||
            info.si_pid != pid) {
            return false;
        }
        code = info.si_code == CLD_EXITED ? info.si_status : 128 + info.si_status;
        if (!leadsGroup) {
            replaceChild(pid, 0);
        }
        return true;
    }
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
    state_->leadsGroup = command.environment.contains(kOwnGroup);
    const pid_t child = fork();
    if (child == 0) {
        if (state_->leadsGroup && setpgid(0, 0) != 0) {
            _exit(kCannotStart);
        }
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
    if (state_->leadsGroup) {
        setpgid(child, child);
    }
    state_->pid = child;
    replaceChild(0, state_->target());
}

Process::~Process() { stop(); }

long Process::id() const { return state_->pid; }

std::optional<int> Process::exitCode() {
    if (!state_->code) {
        static_cast<void>(state_->findEnd(WNOHANG));
    }
    return state_->code;
}

int Process::wait() {
    while (!state_->code) {
        if (!state_->findEnd(0) && errno != EINTR) {
            fail("lost track of process {}", state_->pid);
        }
    }
    return *state_->code;
}

void Process::stop() {
    if (!exitCode()) {
        kill(state_->target(), SIGTERM);
    }
    const auto deadline = std::chrono::steady_clock::now() + kStopTimeout;
    while (!exitCode() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(kPoll);
    }
    if (!exitCode()) {
        kill(state_->target(), SIGKILL);
        wait();
    }
    if (state_->leadsGroup) {
        kill(state_->target(), SIGKILL);
        waitpid(state_->pid, nullptr, 0);
        replaceChild(state_->target(), 0);
        state_->leadsGroup = false;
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
