#include "stagekit/plugin/open_plugin.hpp"

#include <algorithm>
#include <charconv>
#include <exception>
#include <optional>

#include "plugin/library.hpp"
#include "stagekit/plugin/stamp.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

using PluginCall = const IPlugin* (*)(const PluginHost&);

constexpr std::string_view kStampMark = STAGEKIT_STAMP_MARK;

std::string stampIn(const std::filesystem::path& file) {
    const Bytes data = readFile(file);
    const auto mark = std::ranges::search(data, kStampMark);
    if (mark.empty()) {
        fail("{} is not a stagekit plugin, it has no stamp", file.filename().string());
    }
    return {mark.end(), std::ranges::find(mark.end(), data.end(), std::uint8_t{0})};
}

std::optional<int> versionIn(std::string_view stamp) {
    constexpr std::string_view kStart = "stagekit ";
    int version = 0;
    if (!stamp.starts_with(kStart) ||
        std::from_chars(stamp.data() + kStart.size(), stamp.data() + stamp.size(), version).ec !=
            std::errc()) {
        return std::nullopt;
    }
    return version;
}

void requireStamp(const std::filesystem::path& file) {
    const std::string stamp = stampIn(file);
    if (stamp == hostStamp()) {
        return;
    }
    if (const auto version = versionIn(stamp); version && *version < STAGEKIT_SDK_VERSION) {
        fail("it was made for an older version of stagekit. Update the plugin");
    } else if (version && *version > STAGEKIT_SDK_VERSION) {
        fail("it was made for a newer version of stagekit. Update this program");
    }
    fail("{} was built for \"{}\", this is \"{}\"", file.filename().string(), stamp, hostStamp());
}

const IPlugin* start(const Library& library, const PluginHost& host,
                     const std::filesystem::path& file) {
    const auto call = reinterpret_cast<PluginCall>(library.find("stagekit_plugin"));
    if (call == nullptr) {
        fail("{} is not a stagekit plugin, it has no stagekit_plugin", file.filename().string());
    }
    try {
        return call(host);
    } catch (const std::exception& error) {
        fail("{} does not start: {}", file.filename().string(), error.what());
    }
}

}  // namespace

std::string_view hostStamp() { return STAGEKIT_STAMP; }

const IPlugin& openPlugin(const std::filesystem::path& file, const PluginHost& host) {
    requireStamp(file);
    const Library library(file);
    const IPlugin* plugin = start(library, host, file);
    if (plugin == nullptr) {
        fail("{} gave no plugin", file.filename().string());
    }
    return *plugin;
}

}  // namespace stagekit
