#include "play/game_home.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <nlohmann/json.hpp>

#include "game/stage_files.hpp"
#include "mod/other_mods.hpp"
#include "port/crash_file.hpp"
#include "port/home.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit::play {
namespace {

constexpr std::string_view kProgram = "build/CourageReborn.app/Contents/MacOS/CourageReborn";
constexpr std::string_view kUnusedKey = "key:115";
constexpr std::array<std::string_view, 20> kControls{
    "a",     "b",      "x",   "y",     "z",     "l",      "r",   "start", "cup",   "cdown",
    "cleft", "cright", "dup", "ddown", "dleft", "dright", "sup", "sdown", "sleft", "sright"};

bool isIdLetter(char letter) {
    return std::isalnum(static_cast<unsigned char>(letter)) != 0 || letter == '_' ||
           letter == '-' || letter == '.';
}

std::string modId(const std::filesystem::path& mod) {
    const auto about = parseJson(readText(mod / "mod.json"), DamagedJson::IsDiscarded);
    const auto id = about.is_object() ? about.value("id", std::string()) : std::string();
    if (id.empty() || id.front() == '.' || !std::ranges::all_of(id, isIdLetter)) {
        fail("{} has no usable id", (mod / "mod.json").string());
    }
    return id;
}

void removeStage(const std::filesystem::path& mods, const std::filesystem::path& stage) {
    std::vector<std::filesystem::path> old;
    for (const auto& mod : std::filesystem::directory_iterator(mods)) {
        if (std::filesystem::exists(mod.path() / kModStages / stage)) {
            old.push_back(mod.path());
        }
    }
    for (const std::filesystem::path& mod : old) {
        std::filesystem::remove_all(mod);
    }
}

}  // namespace

GameHome::GameHome(const std::filesystem::path& root)
    : root_(std::filesystem::absolute(root)), data_(courage::dataIn(root_)) {}

std::optional<Crash> GameHome::findCrash(std::filesystem::file_time_type since) const {
    return courage::findCrash(data_, since);
}

void GameHome::install(const std::filesystem::path& mod) const {
    const std::filesystem::path source = std::filesystem::canonical(mod);
    const std::filesystem::path target = mods() / modId(source);
    std::filesystem::create_directories(mods());
    std::filesystem::remove_all(target);
    for (const std::filesystem::path& stage : modStages(source)) {
        removeStage(mods(), stage.filename());
    }
    courage::copyMod(source, mods());
}

void GameHome::configure(const GameSettings& settings) const {
    const std::filesystem::path file = data_ / "config.ini";
    GameSettings all = readGameSettings(file);
    for (const auto& [section, values] : settings) {
        for (const auto& [key, value] : values) {
            all[section][key] = value;
        }
    }
    writeGameSettings(file, all);
}

void GameHome::makeUnattended() const {
    GameSettings settings{
        {"qol", {{"intro_skip", "1"}, {"display_skip", "1"}, {"title_skip", "1"}}},
        {"game", {{"creact_mode", "1"}}}};
    for (const std::string_view control : kControls) {
        for (const char* slot : {"_0", "_1"}) {
            settings["input"][std::string(control) + slot] = kUnusedKey;
        }
    }
    configure(settings);
    const std::filesystem::path crashes = data_ / "crash_dumps";
    if (std::filesystem::is_directory(crashes)) {
        for (const auto& crash : std::filesystem::directory_iterator(crashes)) {
            if (crash.is_directory()) {
                writeText(crash.path() / "handled", "");
            }
        }
    }
}

std::map<std::string, std::string> GameHome::quietEnvironment() {
    return {{"SDL_AUDIO_DRIVER", "dummy"},
            {"SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT", "0x0000/0x0000"},
            {"SDL_MAC_BACKGROUND_APP", "1"},
            {"SDL_WINDOW_ACTIVATE_WHEN_RAISED", "0"},
            {"SDL_WINDOW_ACTIVATE_WHEN_SHOWN", "0"},
            {"STAGEKIT_OWN_GROUP", "1"}};
}

std::unique_ptr<Process> GameHome::start(
    const std::filesystem::path& disc, const std::filesystem::path& log,
    const std::map<std::string, std::string>& environment) const {
    const std::filesystem::path files = std::filesystem::absolute(cacheFolder() / "game_data");
    if (disc.empty() && !std::filesystem::is_directory(files)) {
        fail("the game data is not installed yet, pass --disc once");
    }
    configure({{"paths", {{"data_path", data_.string()}, {"game_folder", files.string()}}},
               {"game", {{"play_style_chosen", "1"}}}});
    std::filesystem::create_directories(log.parent_path());
    Command command;
    command.program = gameProgram().string();
    command.output = log;
    command.environment = courage::gameEnvironment(root_);
    command.environment.insert(environment.begin(), environment.end());
    if (!disc.empty()) {
        command.arguments = {"--disc", std::filesystem::canonical(disc).string()};
    }
    return std::make_unique<Process>(command);
}

std::filesystem::path gameProgram() {
    const char* chosen = std::getenv("STAGEKIT_GAME");
    const std::filesystem::path path =
        chosen != nullptr ? std::filesystem::path(chosen) : cacheFolder() / kProgram;
    if (!std::filesystem::is_regular_file(path)) {
        fail("{} does not exist, run: stagekit engine", path.string());
    }
    return std::filesystem::absolute(path);
}

}  // namespace stagekit::play
