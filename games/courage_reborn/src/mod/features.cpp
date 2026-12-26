#include "courage/mod/features.hpp"

#include <cstdlib>

#include "stagekit/utility/process.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;

fs::path chooseFolder() {
    if (const char* chosen = std::getenv("STAGEKIT_FEATURES")) {
        return chosen;
    }
    const fs::path shipped = programFolder() / "features";
    return fs::is_directory(shipped) ? shipped : fs::path(STAGEKIT_DEFAULT_FEATURES);
}

}  // namespace

const fs::path& featuresFolder() {
    static const fs::path kFolder = chooseFolder();
    return kFolder;
}

}  // namespace stagekit::courage
