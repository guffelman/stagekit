#include "port/crash_file.hpp"

#include <algorithm>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include "stagekit/utility/demangle.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kFolder = "crash_dumps";
constexpr std::string_view kReport = "crash.txt";
constexpr std::string_view kFinished = "=== END CRASH REPORT ===";
constexpr std::string_view kSignal = "_sigtramp";
constexpr std::string_view kHidden = "(anonymous namespace)::";

std::string shortName(std::string name) {
    for (auto at = name.find(kHidden); at != std::string::npos; at = name.find(kHidden)) {
        name.erase(at, kHidden.size());
    }
    name.erase(std::min(name.find('('), name.size()));
    return name;
}

std::vector<std::string> readCalls(const std::string& report) {
    static const std::regex kCall(R"(^  \[\d+\] .*?0x[0-9A-Fa-f]{8,}\s+(.+?)\s?\+\s?\w+)");
    static const std::regex kLinuxCall(R"(^  \[\d+\] .*\((\w+)\+0x)");
    std::vector<std::string> out;
    std::istringstream lines(report);
    for (std::string line; std::getline(lines, line);) {
        std::smatch call;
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
        const std::string report = readText(file);
        if (report.find(kFinished) != std::string::npos) {
            return Crash{file, readCalls(report)};
        }
    }
    return std::nullopt;
}

}  // namespace stagekit::courage
