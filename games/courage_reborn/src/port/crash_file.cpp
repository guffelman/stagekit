#include "port/crash_file.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "stagekit/utility/demangle.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kFolder = "crash_dumps";
constexpr std::string_view kReport = "crash.txt";
constexpr std::string_view kFinished = "=== END CRASH REPORT ===";
constexpr std::string_view kNamed = "+0x";
constexpr std::string_view kSignal = "_sigtramp";
constexpr std::string_view kSignalLibrary = "libsystem_platform.dylib";
constexpr std::string_view kHidden = "(anonymous namespace)::";
constexpr auto kNamingTimeout = std::chrono::seconds(10);
constexpr auto kPoll = std::chrono::milliseconds(50);

std::string shortName(std::string name) {
    for (auto at = name.find(kHidden); at != std::string::npos; at = name.find(kHidden)) {
        name.erase(at, kHidden.size());
    }
    name.erase(std::min(name.find('('), name.size()));
    return name;
}

std::vector<std::string> readCalls(const std::string& report) {
    static const std::regex kCall(
        R"(^  \[\d+\] .*?0x[0-9A-Fa-f]{8,}(?:  \S+\+0x\w+)?\s+(.+?)\s?\+\s?\w+)");
    static const std::regex kLinuxCall(R"(^  \[\d+\] .*\((\w+)\+0x)");
    static const std::regex kUnnamedCall(R"(^  \[\d+\] 0x\w+  (\S+)\+0x\w+$)");
    std::vector<std::string> out;
    std::istringstream lines(report);
    for (std::string line; std::getline(lines, line);) {
        std::smatch call;
        if (std::regex_search(line, call, kUnnamedCall)) {
            if (call.str(1) == kSignalLibrary) {
                out.clear();
            }
            continue;
        }
        if (!std::regex_search(line, call, kCall) && !std::regex_search(line, call, kLinuxCall)) {
            continue;
        }
        if (call.str(1) == kSignal) {
            out.clear();
        } else {
            out.push_back(shortName(demangle(call[1])));
        }
    }
    return out;
}

bool contains(const std::string& report, std::string_view text) {
    return report.find(text) != std::string::npos;
}

std::optional<std::string> readFinished(const fs::path& file) {
    const auto deadline = fs::last_write_time(file) + kNamingTimeout;
    std::optional<std::string> finished;
    for (;;) {
        std::ostringstream text;
        text << std::ifstream(file, std::ios::binary).rdbuf();
        std::string report = text.str();
        if (contains(report, kFinished)) {
            finished = std::move(report);
        }
        if ((finished && contains(*finished, kNamed)) ||
            fs::file_time_type::clock::now() >= deadline) {
            return finished;
        }
        std::this_thread::sleep_for(kPoll);
    }
}

}  // namespace

std::optional<Crash> findCrash(const fs::path& data, fs::file_time_type since) {
    if (!fs::is_directory(data / kFolder)) {
        return std::nullopt;
    }
    for (const auto& entry : fs::directory_iterator(data / kFolder)) {
        if (entry.last_write_time() < since) {
            continue;
        }
        const fs::path file = entry.is_directory() ? entry.path() / kReport : entry.path();
        if (!fs::is_regular_file(file)) {
            continue;
        }
        if (const auto report = readFinished(file)) {
            return Crash{file, readCalls(*report)};
        }
    }
    return std::nullopt;
}

}  // namespace stagekit::courage
