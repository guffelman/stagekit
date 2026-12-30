#include <algorithm>
#include <iostream>
#include <iterator>
#include <thread>

#include "cli/commands.hpp"
#include "play/engine.hpp"
#include "play/game_home.hpp"
#include "play/ingame.hpp"
#include "play/photo.hpp"
#include "play/test_suite.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::cli {
namespace {

std::filesystem::path modFolder(const std::string& folder, const Options& options) {
    const bool built = std::filesystem::is_regular_file(std::filesystem::path(folder) / "mod.json");
    return built ? folder : buildProject(folder, options);
}

std::vector<std::filesystem::path> modFolders(const Options& options) {
    std::vector<std::filesystem::path> out;
    for (const std::string& folder : options.positional()) {
        out.push_back(modFolder(folder, options));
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

int runScripts(const std::vector<std::string>& arguments) {
    const Options options(
        arguments, {"--disc", "--output", "--mod", "--only", "--shots", "--saved", "--report"});
    std::vector<std::filesystem::path> mods;
    if (const std::string mod = options.text("--mod"); !mod.empty()) {
        mods.push_back(modFolder(mod, options));
    }
    std::vector<play::TestFile> files;
    for (const std::string& path : options.positional()) {
        std::ranges::move(play::readTests(path), std::back_inserter(files));
    }
    if (!options.text("--saved").empty() && options.text("--shots").empty()) {
        fail("--saved compares pictures, so --shots has to say where they go");
    }
    const std::vector<play::TestResult> results = play::runTests(
        play::pickTests(files, options.text("--only")), files,
        {.mods = mods,
         .disc = options.text("--disc"),
         .shots = options.text("--shots"),
         .saved = options.text("--saved")},
        [](const play::TestResult& result) { std::cout << play::lineOf(result) << std::endl; });
    if (const std::string report = options.text("--report"); !report.empty()) {
        writeText(report, play::reportOf(results));
    }
    const auto failed = std::ranges::count_if(
        results, [](const play::TestResult& result) { return !result.problem.empty(); });
    std::cout << results.size() - static_cast<std::size_t>(failed) << " of " << results.size()
              << " tests passed\n";
    return failed == 0 ? 0 : 1;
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
    return {
        {"engine", "[--jobs N]", "download and build the pinned game port", 0, engine},
        {"play", "FOLDER|MOD [--disc DISC]", "start the game with a stage installed", 1, start},
        {"test", "FOLDER|MOD... [--disc DISC] [--shots DIR] [--timeout SECONDS] [--hour 1-23]",
         "visit every spawn and walk through every exit in the game", 1, test},
        {"run",
         "TESTS... [--mod FOLDER|MOD] [--only NAME] [--shots DIR [--saved DIR]] [--report FILE]",
         "run Luau tests in the game, and compare their pictures with the saved ones", 1,
         runScripts},
        {"photo", "VIEWS.json [--mod MOD] [--shots DIR] [--disc DISC]",
         "take pictures of any stage in the game, from any place and at any hour", 1, photo},
        {"walk", "VIEWS.json [--mod MOD] [--disc DISC]",
         "walk Link along the route in the file and fail if he gets stuck", 1, walk}};
}

}  // namespace stagekit::cli
