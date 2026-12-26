#include "stagekit/project/extensions.hpp"

#include <algorithm>

#include "stagekit/project/scripts.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {

namespace fs = std::filesystem;

bool isFromPlugin(std::string_view script) { return script.find('/') != std::string_view::npos; }

fs::path Extensions::plugin(std::string_view name) const {
    return safePath(root_ / kPlugins, name);
}

std::optional<fs::path> Extensions::feature(std::string_view name) const {
    const fs::path folder = safePath(features_, name);
    if (!fs::is_regular_file(folder / kFeatureFile)) {
        return std::nullopt;
    }
    return folder;
}

fs::path Extensions::folder(std::string_view name) const {
    const fs::path installed = plugin(name);
    return fs::is_directory(installed) ? installed : feature(name).value_or(installed);
}

std::vector<std::string> Extensions::featureNames() const {
    std::vector<std::string> out;
    if (!fs::is_directory(features_)) {
        return out;
    }
    for (const auto& entry : fs::directory_iterator(features_)) {
        if (fs::is_regular_file(entry.path() / kFeatureFile)) {
            out.push_back(entry.path().filename().string());
        }
    }
    return out;
}

std::vector<Plugin> Extensions::features() const {
    std::vector<Plugin> out;
    for (const std::string& name : featureNames()) {
        out.push_back(readPlugin(features_ / name));
    }
    std::ranges::sort(out, {}, &Plugin::title);
    return out;
}

fs::path Extensions::script(const fs::path& stage, std::string_view name) const {
    if (!isFromPlugin(name)) {
        return scriptFile(stage, name);
    }
    const std::size_t split = name.find('/');
    return scriptFile(folder(name.substr(0, split)), name.substr(split + 1));
}

ReadModule Extensions::reader() const {
    return [extensions = *this](const std::string& name) -> std::optional<std::string> {
        const fs::path file = extensions.script(extensions.root() / kPlugins, name);
        if (!fs::is_regular_file(file)) {
            return std::nullopt;
        }
        return readText(file);
    };
}

}  // namespace stagekit
