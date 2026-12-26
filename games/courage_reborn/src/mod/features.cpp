#include "courage/mod/features.hpp"

#include <algorithm>
#include <cstdlib>

#include "stagekit/utility/files.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

fs::path chooseFolder() {
    if (const char* chosen = std::getenv("STAGEKIT_FEATURES")) {
        return chosen;
    }
    const fs::path shipped = programFolder() / "features";
    return fs::is_directory(shipped) ? shipped : fs::path(STAGEKIT_DEFAULT_FEATURES);
}

const fs::path& featuresFolder() {
    static const fs::path kFolder = chooseFolder();
    return kFolder;
}

}  // namespace

std::optional<fs::path> findFeature(std::string_view name) {
    const fs::path folder = safePath(featuresFolder(), name);
    if (!fs::is_regular_file(folder / kFeatureFile)) {
        return std::nullopt;
    }
    return folder;
}

std::vector<std::string> featureNames() {
    std::vector<std::string> out;
    if (!fs::is_directory(featuresFolder())) {
        return out;
    }
    for (const auto& entry : fs::directory_iterator(featuresFolder())) {
        if (fs::is_regular_file(entry.path() / kFeatureFile)) {
            out.push_back(entry.path().filename().string());
        }
    }
    return out;
}

std::vector<Plugin> listFeatures() {
    std::vector<Plugin> out;
    for (const std::string& name : featureNames()) {
        out.push_back(readPlugin(featuresFolder() / name));
    }
    std::ranges::sort(out, {}, &Plugin::title);
    return out;
}

}  // namespace stagekit
