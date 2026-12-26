#include <iostream>
#include <memory>

#include "cli/options.hpp"
#include "recipe/build_mod.hpp"
#include "stagekit/framework/framework.hpp"
#include "stagekit/framework/itemkit.hpp"
#include "stagekit/import/convert.hpp"
#include "stagekit/import/effect.hpp"
#include "stagekit/preview/views.hpp"
#include "stagekit/project/project.hpp"
#include "stagekit/stage/check.hpp"

namespace stagekit::cli {
namespace {

int create(const std::vector<std::string>& arguments) {
    const Options options(arguments, {"--name"});
    if (options.positional().size() != 1 || options.text("--name").empty()) {
        fail("usage: stagekit new FOLDER --name NAME");
    }
    Project::create(options.positional()[0], options.text("--name"));
    std::cout << "created " << options.positional()[0] << '\n';
    return 0;
}

int build(const std::vector<std::string>& arguments) {
    const Options options(arguments, {"--output", "--disc", "--previews"});
    if (options.positional().size() != 1) {
        fail("name one stage folder");
    }
    (void)buildProject(options.positional()[0], options);
    return 0;
}

int check(const std::vector<std::string>& arguments) {
    const ModReport report = checkMod(arguments[0]);
    std::cout << "checks passed, rooms: " << report.rooms
              << ", solid triangles: " << report.triangles << '\n';
    return 0;
}

int effect(const std::vector<std::string>& arguments) {
    buildEffect(arguments[0], arguments[1]);
    std::cout << "built " << arguments[1] << '\n';
    return 0;
}

int items(const std::vector<std::string>& arguments) {
    const Options options(arguments, {"--name"});
    if (options.positional().size() != 1) {
        fail("name one mod folder");
    }
    const std::filesystem::path folder = options.positional()[0];
    if (const std::string name = options.text("--name"); !name.empty()) {
        createItemMod(folder, name);
    }
    const BuiltItems built = buildItems(folder);
    for (const BuiltItem& item : built.items) {
        std::cout << std::format("{:>3}  {}\n", item.number, item.name);
    }
    std::cout << "the items are in " << built.source.string() << '\n';
    return 0;
}

int convert(const std::vector<std::string>& arguments) {
    const Options options(arguments, {"--size", "--pixels", "--format"});
    if (options.positional().size() != 2) {
        fail("name the file to convert and the file to make");
    }
    const std::string& target = options.positional()[1];
    convertFile(options.positional()[0], target,
                {.size = static_cast<float>(options.number("--size", 0)),
                 .pixels = options.number("--pixels", 0),
                 .format = options.text("--format")});
    std::cout << "made " << target << '\n';
    return 0;
}

int pack(const std::vector<std::string>& arguments) {
    const Options options(arguments, {"--output"});
    if (options.positional().size() != 1) {
        fail("name one mod folder");
    }
    const std::filesystem::path folder = options.positional()[0];
    const auto framework = std::move(builtInFrameworks().front());
    const std::string name = framework->readMod(folder).id + "." + framework->modFileType();
    const std::string file = options.text("--output", name);
    framework->packMod(folder, file);
    std::cout << file << '\n';
    return 0;
}

}  // namespace

std::string buildProject(const std::string& source, const Options& options) {
    const Project project = Project::load(source);
    const std::string disc = options.text("--disc");
    const auto game = disc.empty() ? nullptr : std::make_unique<GameData>(disc);
    const Stage stage = project.build(game.get());
    if (const std::string previews = options.text("--previews"); !previews.empty()) {
        preview::writePreviews(stage, previews);
    }
    for (const Exit& exit : stage.exits()) {
        if (!game && exit.stage != stage.name()) {
            std::cout << "not checked: exit to " << exit.stage << ", pass --disc to check it\n";
        }
    }
    const std::filesystem::path folder =
        std::filesystem::path(options.text("--output", "build")) / project.mod.id;
    if (!buildMod(project.mod, stage, folder, game.get())) {
        fail("the stage has problems, nothing was built");
    }
    return folder.string();
}

std::vector<Command> projectCommands() {
    return {{"new", "FOLDER --name NAME", "create a one room stage to start from", 1, create},
            {"build", "FOLDER [--disc DISC] [--output DIR] [--previews DIR]",
             "build a stage folder into a mod", 1, build},
            {"check", "MOD", "validate a built mod", 1, check},
            {"effect", "SCRIPT FOLDER", "build an effect with a Blender script", 2, effect},
            {"items", "MOD [--name NAME]", "build the items of a mod, --name starts a new mod", 1,
             items},
            {"convert", "FILE OUT [--size UNITS] [--pixels N] [--format FORMAT]",
             "turn a model or picture into one the game reads, or back", 2, convert},
            {"pack", "MOD [--output FILE]", "put a built mod in one file to share", 1, pack}};
}

}  // namespace stagekit::cli
