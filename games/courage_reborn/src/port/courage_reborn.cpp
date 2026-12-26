#include "courage/port/courage_reborn.hpp"

#include <algorithm>
#include <format>

#include "courage/embedded.hpp"
#include "courage/mod/features.hpp"
#include "courage/mod/script_guide.hpp"
#include "link/link_setup.hpp"
#include "mod/mod_contents.hpp"
#include "mod/mod_files.hpp"
#include "mod/other_mods.hpp"
#include "mod/shader_code.hpp"
#include "mod/texture_files.hpp"
#include "port/home.hpp"
#include "port/mod_options.hpp"
#include "port/read_log.hpp"
#include "stagekit/game/settings.hpp"
#include "stagekit/link/game_link.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kBundleProgram = "Contents/MacOS/CourageReborn";
constexpr std::string_view kSettings = "config.ini";
constexpr std::string_view kSaves = "saves";
constexpr std::string_view kSaveExtension = ".gci";
constexpr std::string_view kTestSave = "stagekit";
constexpr std::string_view kErrorMark = "[error] ";
constexpr std::string_view kLuauMark = "[luau] ";
constexpr std::string_view kNotLoadedMark = " was not loaded: ";

void copySave(const fs::path& from, const fs::path& data) {
    const fs::path saves = data / kSaves;
    fs::create_directories(saves);
    fs::copy_file(from, saves / std::format("{}{}", kTestSave, kSaveExtension),
                  fs::copy_options::overwrite_existing);
}

std::string pathIn(const GameSettings& settings, const std::string& key) {
    const auto paths = settings.find("paths");
    if (paths == settings.end()) {
        return {};
    }
    const auto found = paths->second.find(key);
    return found != paths->second.end() ? found->second : std::string();
}

fs::path chosenData(const GameSettings& settings) {
    const std::string chosen = pathIn(settings, "data_path");
    return chosen.empty() ? courage::userData() : fs::path(chosen);
}

GameSettings settingsIn(const fs::path& data) {
    const fs::path file = data / kSettings;
    return readGameSettings(fs::exists(file) ? file : courage::userData() / kSettings);
}

void configure(const fs::path& data, const fs::path& gameFiles, bool ownSave) {
    GameSettings settings = settingsIn(data);
    settings["paths"] = {{"data_path", data.string()}, {"game_folder", gameFiles.string()}};
    if (ownSave) {
        settings["paths"]["active_save"] = kTestSave;
    }
    settings["game"]["play_style_chosen"] = "1";
    settings["game"]["creact_mode"] = "1";
    for (const char* skip : {"intro_skip", "display_skip", "title_skip"}) {
        settings["qol"][skip] = "1";
    }
    writeGameSettings(data / kSettings, settings);
}

}  // namespace

ShaderCode CourageReborn::shaderCode(std::string_view snippet) const {
    return courage::shaderCode(snippet);
}

ScriptTemplates CourageReborn::templates() const {
    return {courage::embedded::kActorScript, courage::embedded::kStageScript,
            courage::embedded::kFirstTest};
}

std::unique_ptr<IScriptGuide> CourageReborn::scriptGuide() const {
    return std::make_unique<ScriptGuide>();
}

fs::path CourageReborn::featuresFolder() const { return courage::featuresFolder(); }

void CourageReborn::writeMod(const Mod& mod, const fs::path& folder) const {
    courage::writeMod(mod, folder);
    courage::writeTextures(mod, folder);
}

ModInfo CourageReborn::readMod(const fs::path& folder) const { return courage::readMod(folder); }

std::vector<fs::path> CourageReborn::modFiles(const fs::path& folder) const {
    return courage::modFiles(folder);
}

void CourageReborn::packMod(const fs::path& folder, const fs::path& file) const {
    courage::packMod(folder, file);
}

std::vector<std::string> CourageReborn::modClaims(const fs::path& folder) const {
    return courage::modClaims(folder);
}

std::vector<fs::path> CourageReborn::defaultPaths() const {
#ifdef __APPLE__
    return {"/Applications/CourageReborn.app", "/Applications/Courage Reborn.app",
            courage::homeFolder() / "Applications/CourageReborn.app"};
#else
    return {};
#endif
}

fs::path CourageReborn::findProgram(const fs::path& chosen) const {
    const fs::path program = fs::is_directory(chosen) ? chosen / kBundleProgram : chosen;
    if (!fs::is_regular_file(program)) {
        fail("{} is not Courage Reborn", chosen.string());
    }
    return fs::absolute(program);
}

fs::path CourageReborn::savesFolder() const {
    const GameSettings settings = readGameSettings(courage::userData() / kSettings);
    const std::string chosen = pathIn(settings, "save_folder");
    return chosenData(settings) / (chosen.empty() ? std::string(kSaves) : chosen);
}

bool CourageReborn::isSave(const fs::path& file) const {
    return file.extension() == kSaveExtension;
}

std::vector<SavedGame> CourageReborn::savedGames(const fs::path& file) const {
    return SaveCard::read(readFile(file)).games();
}

GameOptions CourageReborn::readOptions(const fs::path& home) const {
    GameOptions options = knownOptions();
    readConfig(options, settingsIn(courage::dataIn(home)));
    return options;
}

void CourageReborn::setOption(const fs::path& home, const std::string& id,
                              const OptionValue& value) const {
    const fs::path data = courage::dataIn(home);
    GameSettings settings = settingsIn(data);
    writeConfig(settings, id, value);
    fs::create_directories(data);
    writeGameSettings(data / kSettings, settings);
}

GameOptions CourageReborn::readModOptions(const fs::path& home, const fs::path& folder) const {
    return courage::readModOptions(courage::dataIn(home), folder);
}

void CourageReborn::setModOption(const fs::path& home, const fs::path& folder,
                                 const std::string& id, const OptionValue& value) const {
    courage::setModOption(courage::dataIn(home), folder, id, value);
}

void CourageReborn::resetModOptions(const fs::path& home, const fs::path& folder) const {
    courage::resetModOptions(courage::dataIn(home), folder);
}

Command CourageReborn::prepare(const Launch& launch) const {
    const fs::path home = fs::absolute(launch.home);
    const fs::path data = courage::dataIn(home);
    if (launch.disc.empty() && !fs::is_directory(launch.gameFiles)) {
        fail("Courage Reborn needs the files of your game disc, choose the disc once");
    }
    const fs::path mods = data / "mods";
    fs::remove_all(mods);
    writeMod(launch.mod, mods / launch.mod.info.id);
    fs::create_directories(mods / launch.mod.info.id / "textures");
    for (const fs::path& other : launch.otherMods) {
        courage::copyMod(other, mods);
    }
    if (launch.link != nullptr) {
        StartPlace start = launch.start;
        if (launch.save) {
            const auto card = SaveCard::read(readFile(launch.save->file));
            start.save = {launch.save->slot, card.nativeGame(launch.save->slot)};
        }
        launch.link->install(mods, courage::linkSetup(), start);
    }
    if (launch.save) {
        copySave(launch.save->file, data);
    }
    fs::create_directories(launch.gameFiles.parent_path());
    configure(data, fs::absolute(launch.gameFiles), launch.save.has_value());
    Command command;
    command.program = launch.program.string();
    command.environment = courage::gameEnvironment(home);
    if (!launch.disc.empty()) {
        command.arguments = {"--disc", fs::canonical(launch.disc).string()};
    }
    return command;
}

void CourageReborn::refresh(const Mod& mod, const fs::path& home) const {
    writeMod(mod, courage::dataIn(fs::absolute(home)) / "mods" / mod.info.id);
}

void CourageReborn::installLink(GameLink& link) const {
    const fs::path file = courage::userData() / kSettings;
    if (!fs::exists(file)) {
        fail("start Courage Reborn once by itself first, then connect");
    }
    link.install(chosenData(readGameSettings(file)) / "mods", courage::linkSetup());
}

LogLine CourageReborn::readLogLine(std::string_view line) const {
    return courage::readLogLine(line);
}

std::optional<std::string> CourageReborn::findProblem(std::string_view line) const {
    const std::size_t error = line.find(kErrorMark);
    if (error != std::string_view::npos) {
        const std::string_view text = line.substr(error + kErrorMark.size());
        if (text.starts_with(kLuauMark)) {
            return std::string(text.substr(kLuauMark.size()));
        }
        if (text.starts_with(std::format("[{}", courage::kLogName))) {
            return std::string(text.substr(text.find(']') + 2));
        }
    }
    if (line.find(kNotLoadedMark) != std::string_view::npos) {
        return std::string(line.substr(line.rfind("] ") + 2));
    }
    return std::nullopt;
}

}  // namespace stagekit
