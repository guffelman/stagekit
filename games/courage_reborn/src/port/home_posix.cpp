#include "port/home.hpp"

#include <cstdlib>
#include <string_view>

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kUserData = "Linifadomra/CourageReborn";
constexpr std::string_view kSettings = "config.ini";

}  // namespace

fs::path homeFolder() {
    const char* home = std::getenv("HOME");
    return home != nullptr ? fs::path(home) : fs::path();
}

#ifdef __APPLE__
constexpr std::string_view kApplicationData = "Library/Application Support";

fs::path userData() { return homeFolder() / kApplicationData / kUserData; }
fs::path dataIn(const fs::path& home) { return home / kApplicationData / kUserData; }

Environment gameEnvironment(const fs::path& home) {
    return {{"HOME", home.string()}, {"CFFIXED_USER_HOME", home.string()}};
}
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

fs::path userSettings(const fs::path&) { return userData() / kSettings; }

fs::path settingsIn(const fs::path& home) { return dataIn(home) / kSettings; }

fs::path ownProgram(const fs::path& program, const fs::path&) { return program; }

}  // namespace stagekit::courage
