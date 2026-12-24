#include "framework/courage_reborn/home.hpp"

#include <cstdlib>
#include <string_view>

#include "stagekit/utility/error.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kUserData = "Linifadomra/CourageReborn";

}  // namespace

fs::path homeFolder() {
    const char* home = std::getenv("HOME");
    return home != nullptr ? fs::path(home) : fs::path();
}

#if defined(__APPLE__)
constexpr std::string_view kApplicationData = "Library/Application Support";

fs::path userData() { return homeFolder() / kApplicationData / kUserData; }
fs::path dataIn(const fs::path& home) { return home / kApplicationData / kUserData; }

Environment gameEnvironment(const fs::path& home) {
    return {{"HOME", home.string()}, {"CFFIXED_USER_HOME", home.string()}};
}
#elif defined(_WIN32)
fs::path userData() { return {}; }
fs::path dataIn(const fs::path&) {
    fail(
        "Courage Reborn always uses your real saves and mods on Windows, so Play is off there. "
        "The exported mod still works");
}
Environment gameEnvironment(const fs::path&) { return {}; }
#else
fs::path userData() {
    const char* data = std::getenv("XDG_DATA_HOME");
    if (data != nullptr && *data != '\0') {
        return fs::path(data) / kUserData;
    }
    return homeFolder() / ".local/share" / kUserData;
}
fs::path dataIn(const fs::path& home) { return home / kUserData; }

Environment gameEnvironment(const fs::path& home) { return {{"XDG_DATA_HOME", home.string()}}; }
#endif

}  // namespace stagekit::courage
