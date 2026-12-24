#include "framework/courage_reborn/read_log.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace stagekit::courage {
namespace {

using Level = LogLine::Level;
using Source = LogLine::Source;

constexpr std::string_view kPetrichor = "Petrichor";
constexpr std::string_view kAugment = "Augment";
constexpr std::string_view kRainfall = "rf.";
constexpr std::string_view kScriptProblems = "lua_util.cpp";
constexpr std::size_t kClock = 11;
constexpr std::size_t kClockLength = 8;

using Name = std::pair<std::string_view, std::string_view>;
constexpr std::array kModdingFiles{
    Name{"host.cpp", kPetrichor},        Name{"registry.cpp", kPetrichor},
    Name{"runtime.cpp", kPetrichor},     Name{"overrides.cpp", kPetrichor},
    Name{"events.cpp", kPetrichor},      Name{"timers.cpp", kPetrichor},
    Name{kScriptProblems, kPetrichor},   Name{"hooks.cpp", kAugment},
    Name{"augment_mixin.cpp", kAugment}, Name{"augment_native.cpp", kAugment},
};
constexpr std::array kPetrichorTags{std::string_view("luau"), std::string_view("mod"),
                                    std::string_view("net")};
constexpr std::array kLevels{
    std::pair{std::string_view("debug"), Level::Debug},
    std::pair{std::string_view("trace"), Level::Debug},
    std::pair{std::string_view("info"), Level::Info},
    std::pair{std::string_view("warning"), Level::Warning},
    std::pair{std::string_view("error"), Level::Error},
    std::pair{std::string_view("critical"), Level::Error},
};

std::optional<std::string_view> takeTag(std::string_view& text) {
    const std::size_t end = text.find("] ");
    if (!text.starts_with('[') || end == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view tag = text.substr(1, end - 1);
    text.remove_prefix(end + 2);
    return tag;
}

Level levelOf(std::string_view name) {
    const auto found = std::ranges::find(kLevels, name, &decltype(kLevels)::value_type::first);
    return found == kLevels.end() ? Level::Info : found->second;
}

LogLine rainfallLine(std::string_view text) {
    return {.source = Source::Engine,
            .level = levelOf(text.substr(0, text.find(':'))),
            .text = std::string(text)};
}

void nameMod(LogLine& line, std::string_view file, std::string_view text) {
    const auto known = std::ranges::find(kModdingFiles, file, &Name::first);
    if (known == kModdingFiles.end()) {
        return;
    }
    line.source = Source::Mods;
    line.mod = known->second;
    if (file == kScriptProblems) {
        line.mod = text.substr(0, text.find(": "));
    } else if (const auto tag = takeTag(text);
               tag && std::ranges::find(kPetrichorTags, *tag) == kPetrichorTags.end()) {
        line.mod = *tag;
    }
    line.text = text;
}

}  // namespace

LogLine readLogLine(std::string_view line) {
    std::string_view rest = line;
    const auto stamp = takeTag(rest);
    if (stamp && stamp->starts_with(kRainfall)) {
        return rainfallLine(rest);
    }
    const auto file = takeTag(rest);
    const auto level = takeTag(rest);
    if (!stamp || !file || !level || stamp->size() < kClock + kClockLength) {
        return {.text = std::string(line)};
    }
    LogLine out{.level = levelOf(*level),
                .time = std::string(stamp->substr(kClock, kClockLength)),
                .text = std::string(rest)};
    nameMod(out, *file, rest);
    return out;
}

}  // namespace stagekit::courage
