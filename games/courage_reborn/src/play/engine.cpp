#include "play/engine.hpp"

#include <cstdlib>

#include "courage/embedded.hpp"
#include "play/game_home.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit::play {
namespace {

constexpr const char* kRepoUrl = "https://github.com/Linifadomra/Courage-Rebirthed.git";
constexpr const char* kCommit = "9f035402340b69f4e96da188468668023b343a06";

class Builder {
public:
    explicit Builder(unsigned jobs)
        : cache_(std::filesystem::absolute(cacheFolder())), jobs_(jobs) {}

    void run() {
        for (const char* tool : {"git", "python3", "bun"}) {
            runOrFail(tool, {"--version"});
        }
        fetchSource();
        applyPatch();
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

    void fetchSource() const {
        if (!std::filesystem::is_directory(source_ / ".git")) {
            std::filesystem::create_directories(cache_);
            runOrFail("git", {"clone", "--quiet", kRepoUrl, source_.string()});
        }
        const std::string commit = std::string(kCommit) + "^{commit}";
        if (tryRun("git", {"cat-file", "-e", commit}, source_, true) != 0) {
            runOrFail("git", {"fetch", "--quiet", "origin", kCommit}, source_);
        }
        runOrFail("git", {"checkout", "--quiet", kCommit}, source_);
        runOrFail("git", {"submodule", "update", "--quiet", "--init", "--recursive"}, source_);
    }

    void applyPatch() const {
        const std::filesystem::path patch = cache_ / "augment_manifest.patch";
        const std::filesystem::path target = source_ / "pc/external/augment";
        writeText(patch, courage::embedded::kManifestPatch);
        if (tryRun("git", {"apply", "--reverse", "--check", patch.string()}, target, true) != 0) {
            runOrFail("git", {"checkout", "--quiet", "--", "."}, target);
            runOrFail("git", {"apply", patch.string()}, target);
            std::filesystem::remove(cache_ / "build/augment.bin");
        }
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
    std::filesystem::path tools_ = cache_ / "python/bin";
    unsigned jobs_;
};

}  // namespace

std::filesystem::path buildEngine(unsigned jobs) {
    Builder(jobs).run();
    return gameProgram();
}

}  // namespace stagekit::play
