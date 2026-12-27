#include "stagekit/plugin/open_plugin.hpp"

#include <algorithm>
#include <exception>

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
    const std::string stamp = stampIn(file);
    if (stamp != hostStamp()) {
        fail("{} was built for \"{}\", this is \"{}\"", file.filename().string(), stamp,
             hostStamp());
    }
    const Library library(file);
    const IPlugin* plugin = start(library, host, file);
    if (plugin == nullptr) {
        fail("{} gave no plugin", file.filename().string());
    }
    return *plugin;
}

}  // namespace stagekit
