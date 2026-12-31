#include "port/launcher.hpp"

#include <format>

#include "courage/mod/built_mod.hpp"
#include "link/link_setup.hpp"
#include "mod/other_mods.hpp"
#include "port/home.hpp"
#include "port/mods.hpp"
#include "port/settings_place.hpp"
#include "stagekit/formats/save_card.hpp"
#include "stagekit/link/game_link.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kBundleProgram = "Contents/MacOS/CourageReborn";
constexpr std::string_view kTestSave = "stagekit";

void copySave(const fs::path& from, const fs::path& data) {
    const fs::path saves = data / kSaves;
    fs::create_directories(saves);
    fs::copy_file(from, saves / std::format("{}{}", kTestSave, kSaveExtension),
                  fs::copy_options::overwrite_existing);
}

void configure(const GamePlace& place, const fs::path& gameFiles, bool ownSave) {
    GameSettings settings = settingsOf(place);
    settings["paths"] = {{"data_path", dataIn(place.home).string()},
                         {"game_folder", gameFiles.string()}};
    if (ownSave) {
        settings["paths"]["active_save"] = kTestSave;
    }
    settings["game"]["play_style_chosen"] = "1";
    settings["game"]["creact_mode"] = "1";
    for (const char* skip : {"intro_skip", "display_skip", "title_skip"}) {
        settings["qol"][skip] = "1";
    }
    writeSettings(place.home, settings);
}

}  // namespace

std::vector<fs::path> Launcher::defaultPaths() const {
#ifdef __APPLE__
    return {"/Applications/CourageReborn.app", "/Applications/Courage Reborn.app",
            homeFolder() / "Applications/CourageReborn.app"};
#else
    return {};
#endif
}

fs::path Launcher::findProgram(const fs::path& chosen) const {
    const fs::path program = fs::is_directory(chosen) ? chosen / kBundleProgram : chosen;
    if (!fs::is_regular_file(program)) {
        fail("{} is not Courage Reborn", chosen.string());
    }
    return fs::absolute(program);
}

Command Launcher::prepare(const Launch& launch) const {
    const fs::path home = fs::absolute(launch.home);
    Command command;
    command.environment = gameEnvironment(home);
    const fs::path data = safeData(home);
    if (launch.disc.empty() && !fs::is_directory(launch.gameFiles)) {
        fail("Courage Reborn needs the files of your game disc, choose the disc once");
    }
    const fs::path mods = data / "mods";
    fs::remove_all(mods);
    const Mod& mod = courageMod(*launch.mod);
    writeWhole(mod, mods / mod.info.id);
    fs::create_directories(mods / mod.info.id / "textures");
    for (const fs::path& other : launch.otherMods) {
        copyMod(other, mods);
    }
    if (launch.link != nullptr) {
        StartPlace start = launch.start;
        if (launch.save) {
            const auto card = SaveCard::read(readFile(launch.save->file));
            start.save = {launch.save->slot, card.nativeGame(launch.save->slot)};
        }
        launch.link->install(mods, linkSetup(), start);
    }
    if (launch.save) {
        copySave(launch.save->file, data);
    }
    fs::create_directories(launch.gameFiles.parent_path());
    configure({launch.program, home}, fs::absolute(launch.gameFiles), launch.save.has_value());
    const fs::path program = ownProgram(launch.program, home);
    command.program = program.string();
    if (program != launch.program) {
        command.folder = program.parent_path();
    }
    if (!launch.disc.empty()) {
        command.arguments = {"--disc", fs::canonical(launch.disc).string()};
    }
    return command;
}

void Launcher::refresh(const IMod& mod, const fs::path& home) const {
    writeWhole(courageMod(mod), safeData(fs::absolute(home)) / "mods" / mod.info().id);
}

void Launcher::installLink(GameLink& link, const fs::path& program) const {
    const fs::path file = userSettings(program);
    if (!fs::exists(file)) {
        fail("start Courage Reborn once by itself first, then connect");
    }
    link.install(chosenData(readGameSettings(file)) / "mods", linkSetup());
}

}  // namespace stagekit::courage
