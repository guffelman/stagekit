#include "play/engine.hpp"

#include <cstdlib>

#include "courage/embedded.hpp"
#include "play/game_home.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit::play {
namespace {

constexpr const char* kRepoUrl = "https://github.com/Linifadomra/Courage-Reborn.git";
constexpr const char* kCommit = "c85b4a8b9271b4b5e13d39a63bdaa316b9bac688";

class Builder {
public:
    explicit Builder(unsigned jobs)
        : cache_(std::filesystem::absolute(cacheFolder())), jobs_(jobs) {}

    void run() {
        for (const char* tool : {"git", "python3", "bun"}) {
            runOrFail(tool, {"--version"});
        }
        if (!isCurrent()) {
            fetchSource();
            applyPatch();
        }
        installTools();
        compile();
    }

private:
    [[nodiscard]] int tryRun(const std::string& program, std::vector<std::string> arguments,
                             const std::filesystem::path& folder = {}, bool quiet = false) const {
        Command command;
        command.program = program;
        command.arguments = std::move(arguments);
        command.folder = folder;
        command.output = quiet ? "/dev/null" : "";
        const char* path = std::getenv("PATH");
        command.environment["PATH"] =
            tools_.string() + ":" + (path != nullptr ? path : "/usr/bin:/bin");
        return stagekit::run(command);
    }

    void runOrFail(const std::string& program, std::vector<std::string> arguments,
                   const std::filesystem::path& folder = {}) const {
        if (const int code = tryRun(program, std::move(arguments), folder); code != 0) {
            fail("{} failed with exit code {}", program, code);
        }
    }

    [[nodiscard]] bool isPatched() const {
        return tryRun("git", {"apply", "--reverse", "--check", patch_.string()}, augment_, true) ==
               0;
    }

    [[nodiscard]] bool isCurrent() const {
        return std::filesystem::exists(patch_) && std::filesystem::exists(source_ / ".git/HEAD") &&
               readText(source_ / ".git/HEAD").starts_with(kCommit) &&
               readText(patch_) == courage::embedded::kManifestPatch && isPatched();
    }

    void takeBackPatch() const {
        if (std::filesystem::exists(patch_) && isPatched()) {
            runOrFail("git", {"apply", "--reverse", patch_.string()}, augment_);
            std::filesystem::remove(patch_);
        }
        const std::string changes = "git diff --exit-code --name-only --ignore-submodules=all HEAD";
        if (tryRun("git", {"diff", "--exit-code", "--name-only", "--ignore-submodules=all", "HEAD"},
                   source_) != 0 ||
            tryRun("git", {"submodule", "--quiet", "foreach", "--recursive", changes}, source_) !=
                0) {
            fail(
                "the files above were changed in {}, save what you need, then undo it or delete {}",
                source_.string(), source_.string());
        }
    }

    void fetchSource() const {
        if (!std::filesystem::is_directory(source_ / ".git")) {
            std::filesystem::create_directories(cache_);
            runOrFail("git", {"clone", "--quiet", kRepoUrl, source_.string()});
        }
        takeBackPatch();
        const std::string commit = std::string(kCommit) + "^{commit}";
        if (tryRun("git", {"cat-file", "-e", commit}, source_, true) != 0) {
            runOrFail("git", {"fetch", "--quiet", kRepoUrl, kCommit}, source_);
        }
        runOrFail("git", {"checkout", "--quiet", kCommit}, source_);
        runOrFail("git", {"submodule", "update", "--quiet", "--init", "--recursive"}, source_);
    }

    void applyPatch() const {
        writeText(patch_, courage::embedded::kManifestPatch);
        std::filesystem::remove(cache_ / "build/augment.bin");
        runOrFail("git", {"apply", patch_.string()}, augment_);
    }

    void installTools() const {
        if (!std::filesystem::exists(tools_ / "python3")) {
            runOrFail("python3", {"-m", "venv", tools_.parent_path().string()});
        }
        runOrFail((tools_ / "python3").string(),
                  {"-m", "pip", "install", "--quiet", "--disable-pip-version-check", "cmake==4.2.*",
                   "ninja==1.13.*", "libclang==18.1.1"});
    }

    void compile() const {
        const std::filesystem::path languages = cache_ / "apple_languages.cmake";
        const std::filesystem::path build = cache_ / "build";
        writeText(languages, courage::embedded::kAppleLanguages);
        runOrFail((tools_ / "cmake").string(),
                  {"-G", "Ninja", "-S", (source_ / "pc").string(), "-B", build.string(),
                   "-DCMAKE_BUILD_TYPE=RelWithDebInfo", "-DCR_AUGMENT_MANIFEST=ON",
                   "-DPython3_EXECUTABLE=" + (tools_ / "python3").string(),
                   "-DCMAKE_MAKE_PROGRAM=" + (tools_ / "ninja").string(),
                   "-DCPM_SOURCE_CACHE=" + (cache_ / "cpm").string(),
                   "-DCMAKE_PROJECT_CourageReborn_INCLUDE=" + languages.string()});
        runOrFail((tools_ / "ninja").string(), {"-C", build.string(), std::format("-j{}", jobs_)});
    }

    std::filesystem::path cache_;
    std::filesystem::path source_ = cache_ / "engine";
    std::filesystem::path augment_ = source_ / "pc/external/augment";
    std::filesystem::path patch_ = cache_ / "augment_manifest.patch";
    std::filesystem::path tools_ = cache_ / "python/bin";
    unsigned jobs_;
};

}  // namespace

std::filesystem::path buildEngine(unsigned jobs) {
    Builder(jobs).run();
    return gameProgram();
}

}  // namespace stagekit::play
