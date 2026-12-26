#include "stagekit/framework/plugin.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

bool isPlain(std::string_view name) {
    return !name.empty() && std::ranges::all_of(name, [](char letter) {
        return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') ||
               letter == '_';
    });
}

}  // namespace

Plugin readPlugin(const std::filesystem::path& folder) {
    const std::filesystem::path file = folder / kPluginFile;
    if (!std::filesystem::is_regular_file(file)) {
        fail("{} is not a plugin, it has no {}", folder.string(), kPluginFile);
    }
    try {
        const json in = json::parse(readText(file));
        const auto text = [&](const char* key) { return in.value(key, std::string()); };
        Plugin out{text("name"), text("title"), text("about"), text("version"), text("author")};
        if (!isPlain(out.name)) {
            fail("the name in {} may only have small letters, digits and _", file.string());
        }
        if (out.title.empty()) {
            out.title = out.name;
        }
        return out;
    } catch (const json::exception& error) {
        fail("{} is damaged: {}", file.string(), error.what());
    }
}

}  // namespace stagekit
