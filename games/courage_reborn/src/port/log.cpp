#include "port/log.hpp"

#include <format>
#include <regex>

#include "mod/mod_contents.hpp"
#include "port/crash_file.hpp"
#include "port/home.hpp"
#include "port/read_log.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kErrorMark = "[error] ";
constexpr std::string_view kLuauMark = "[luau] ";
constexpr std::string_view kNotLoadedMark = " was not loaded: ";

std::string shortPlaces(std::string_view text) {
    static const std::regex kPlace(R"re(\[string "(?:[^"\]]*\.)?([^".\]]+)"\])re");
    return std::regex_replace(std::string(text), kPlace, "$1.luau");
}

}  // namespace

LogLine Log::readLogLine(std::string_view line) const { return courage::readLogLine(line); }

std::optional<Crash> Log::findCrash(const fs::path& home, fs::file_time_type since) const {
    return courage::findCrash(dataIn(home), since);
}

std::optional<std::string> Log::findProblem(std::string_view line) const {
    const std::size_t error = line.find(kErrorMark);
    if (error != std::string_view::npos) {
        const std::string_view text = line.substr(error + kErrorMark.size());
        if (text.starts_with(kLuauMark)) {
            return shortPlaces(text.substr(kLuauMark.size()));
        }
        if (text.starts_with(std::format("[{}", kLogName))) {
            return shortPlaces(text.substr(text.find(']') + 2));
        }
    }
    if (line.find(kNotLoadedMark) != std::string_view::npos) {
        return std::string(line.substr(line.rfind("] ") + 2));
    }
    return std::nullopt;
}

std::string Log::explainCrash(const Crash& crash, const Doing& doing) const {
    return courage::explainCrash(crash, doing);
}

}  // namespace stagekit::courage
