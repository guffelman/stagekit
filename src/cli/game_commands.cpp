#include <algorithm>
#include <iostream>
#include <thread>

#include "cli/options.hpp"
#include "play/engine.hpp"
#include "play/game_home.hpp"
#include "play/ingame.hpp"
#include "play/photo.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::cli {
namespace {

std::vector<std::filesystem::path> modFolders(const Options& options) {
    std::vector<std::filesystem::path> out;
    for (const std::string& folder : options.positional()) {
        const bool built =
            std::filesystem::is_regular_file(std::filesystem::path(folder) / "mod.json");
        out.emplace_back(built ? folder : buildProject(folder, options));
    }
    if (out.empty()) {
        fail("name at least one stage folder or mod");
    }
    return out;
}

int engine(const std::vector<std::string>& arguments) {
    const Options options(arguments, {"--jobs"});
    const int spare = static_cast<int>(std::thread::hardware_concurrency()) - 2;
    const int jobs = options.number("--jobs", std::max(1, spare));
    std::cout << "game built at " << play::buildEngine(static_cast<unsigned>(jobs)).string()
              << '\n';
    return 0;
}

int start(const std::vector<std::string>& arguments) {
    const Options options(arguments, {"--disc", "--output"});
    const play::GameHome home(cacheFolder() / "home");
    for (const std::filesystem::path& mod : modFolders(options)) {
        home.install(mod);
    }
    const std::filesystem::path log = cacheFolder() / "runs/play.log";
    const auto game = home.start(options.text("--disc"), log);
    std::cout << "game running, log in " << log.string() << std::endl;
    return game->wait();
}

int test(const std::vector<std::string>& arguments) {
    const Options options(arguments, {"--disc", "--output", "--shots", "--timeout", "--hour"});
    play::testInGame(modFolders(options),
                     {options.text("--disc"), options.text("--shots"),
                      options.number("--timeout", 180), options.number("--hour", 12)});
    return 0;
}

int photo(const std::vector<std::string>& arguments) {
    const Options options(arguments, {"--disc", "--mod", "--shots"});
    play::takePhotos(preview::PhotoPlan::read(options.positional().at(0)),
                     {options.text("--disc"), options.text("--mod"), options.text("--shots", ".")});
    return 0;
}

int walk(const std::vector<std::string>& arguments) {
    const Options options(arguments, {"--disc", "--mod"});
    play::walkRoute(preview::PhotoPlan::read(options.positional().at(0)),
                    {options.text("--disc"), options.text("--mod"), {}});
    return 0;
}

}  // namespace

std::vector<Command> gameCommands() {
    return {{"engine", "[--jobs N]", "download and build the pinned game port", 0, engine},
            {"play", "FOLDER|MOD [--disc DISC]", "start the game with a stage installed", 1, start},
            {"test", "FOLDER|MOD... [--disc DISC] [--shots DIR] [--timeout SECONDS] [--hour 1-23]",
             "visit every spawn and walk through every exit in the game", 1, test},
            {"photo", "VIEWS.json [--mod MOD] [--shots DIR] [--disc DISC]",
             "take pictures of any stage in the game, from any place and at any hour", 1, photo},
            {"walk", "VIEWS.json [--mod MOD] [--disc DISC]",
             "walk Link along the route in the file and fail if he gets stuck", 1, walk}};
}

}  // namespace stagekit::cli
