#include "port/home.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <format>
#include <string>
#include <string_view>

#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/project_paths.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kUserData = "Linifadomra/CourageReborn";
constexpr std::string_view kSettings = "config.ini";
constexpr std::string_view kOwnGames = "stagekit/courage-reborn";
constexpr std::string_view kInterface = "ui";
constexpr std::array<std::string_view, 3> kProgramFiles{".exe", ".dll", ".bin"};

bool isProgramFile(const fs::path& file) {
    return std::ranges::find(kProgramFiles, lowerExtension(file)) != kProgramFiles.end();
}

void copyChanged(const fs::path& from, const fs::path& to) {
    const auto changed = fs::last_write_time(from);
    if (fs::exists(to) && fs::file_size(to) == fs::file_size(from) &&
        fs::last_write_time(to) == changed) {
        return;
    }
    fs::create_directories(to.parent_path());
    fs::copy_file(from, to, fs::copy_options::overwrite_existing);
    fs::last_write_time(to, changed);
}

fs::path ownGame(const fs::path& home) {
    const char* data = std::getenv("LOCALAPPDATA");
    if (data == nullptr) {
        fail("Windows does not say where to keep your copy of the game, LOCALAPPDATA is not set");
    }
    const std::u8string name = fs::absolute(home).lexically_normal().generic_u8string();
    return data / fs::path(kOwnGames) /
           std::format("{:016x}", xxHash64(Bytes(name.begin(), name.end())));
}

}  // namespace

fs::path userData() {
    const char* data = std::getenv("APPDATA");
    return data != nullptr ? data / fs::path(kUserData) : fs::path();
}

fs::path dataIn(const fs::path& home) { return home / kUserData; }

fs::path userSettings(const fs::path& program) {
    return program.empty() ? fs::path() : program.parent_path() / kSettings;
}

fs::path settingsIn(const fs::path& home) { return ownGame(home) / kSettings; }

fs::path ownProgram(const fs::path& program, const fs::path& home) {
    const fs::path own = ownGame(home);
    copyChanged(program, own / program.filename());
    for (const auto& entry : fs::directory_iterator(program.parent_path())) {
        if (isProgramFile(entry.path())) {
            copyChanged(entry.path(), own / entry.path().filename());
        }
    }
    const fs::path pages = program.parent_path() / kInterface;
    for (const auto& entry : fs::recursive_directory_iterator(pages)) {
        if (entry.is_regular_file()) {
            copyChanged(entry.path(), own / kInterface / entry.path().lexically_relative(pages));
        }
    }
    return own / program.filename();
}

Environment gameEnvironment(const fs::path&) { return {}; }

}  // namespace stagekit::courage
