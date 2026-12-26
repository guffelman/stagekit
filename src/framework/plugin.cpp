#include "stagekit/framework/plugin.hpp"

#include <algorithm>
#include <array>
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

std::vector<PluginNeed> readNeeds(const json& in, const std::filesystem::path& file) {
    std::vector<PluginNeed> out;
    for (const json& need : in.value("needs", json::array())) {
        PluginNeed one{need.at("name").get<std::string>(), need.at("address").get<std::string>()};
        if (!isPlain(one.name) || !one.address.starts_with("https://")) {
            fail("{} needs a plugin without a plain name and an https address", file.string());
        }
        out.push_back(std::move(one));
    }
    return out;
}

std::vector<std::string> readLibraryNames(const json& in, const std::filesystem::path& file) {
    static constexpr std::array<std::string_view, 4> kTaken{"main.luau", "mod.json", "scripts",
                                                            "assets"};
    auto out = in.value("libraries", std::vector<std::string>());
    for (const std::string& name : out) {
        const std::filesystem::path path(name);
        if (name.empty() || name.starts_with('.') || path.filename() != path ||
            std::ranges::find(kTaken, name) != kTaken.end()) {
            fail("{} may not have a library named \"{}\"", file.string(), name);
        }
    }
    return out;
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
        Plugin out{text("name"),
                   text("title"),
                   text("about"),
                   text("version"),
                   text("author"),
                   readNeeds(in, file),
                   readLibraryNames(in, file)};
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

std::map<std::string, Bytes> readLibraries(const std::filesystem::path& folder,
                                           const Plugin& plugin) {
    namespace fs = std::filesystem;
    std::map<std::string, Bytes> out;
    const auto add = [&](const fs::path& file) {
        out[file.lexically_relative(folder).generic_string()] = readFile(file);
    };
    for (const std::string& name : plugin.libraries) {
        const fs::path library = folder / name;
        if (fs::is_regular_file(library)) {
            add(library);
        } else if (fs::is_directory(library)) {
            for (const auto& entry : fs::recursive_directory_iterator(library)) {
                if (entry.is_regular_file()) {
                    add(entry.path());
                }
            }
        } else {
            fail("the plugin {} has no {}", plugin.title, name);
        }
    }
    return out;
}

}  // namespace stagekit
