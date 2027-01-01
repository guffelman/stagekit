#include "play/test_suite.hpp"

#include <algorithm>
#include <format>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>

#include "courage/embedded.hpp"
#include "mod/script_libraries.hpp"
#include "play/game_home.hpp"
#include "play/probe.hpp"
#include "stagekit/framework/script_info.hpp"
#include "stagekit/play/test_photo.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"
#include "stagekit/utility/text.hpp"

namespace stagekit::play {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr int kStartSeconds = 90;
constexpr int kSilentSeconds = 30;
constexpr std::string_view kTestFolder = "tests";
constexpr std::string_view kTestReport = "test ";

TestFile readTest(const fs::path& path) {
    TestFile out{path.stem().string(), readText(path), {}};
    out.tests = readScriptInfo(out.code).tests;
    if (out.tests.empty()) {
        fail("{} has no test, a test is a function whose name starts with test", path.string());
    }
    return out;
}

std::string runnerScript(const std::vector<TestName>& tests) {
    std::string list;
    for (const auto& [file, test] : tests) {
        list += std::format(
            "\t{{ file = {0}, name = {1}, load = function() return require({2}) end }},\n",
            json(file).dump(), json(test).dump(),
            json(std::format("{}.{}", kTestFolder, file)).dump());
    }
    std::string out(courage::embedded::kTestRunner);
    replaceAll(out, "@tests@", list);
    return out;
}

std::map<std::string, std::string> modulesOf(const std::vector<TestFile>& files) {
    std::map<std::string, std::string> out;
    for (const auto& [name, text] : scriptLibraries()) {
        out[std::string(name)] = text;
    }
    for (const TestFile& file : files) {
        out[std::format("{}/{}", kTestFolder, file.name)] = file.code;
    }
    return out;
}

class SuiteRun {
public:
    SuiteRun(std::vector<TestName> tests, const std::vector<TestFile>& files, const TestRun& run,
             const SeeResult& see)
        : left_(std::move(tests)), files_(files), run_(run), see_(see) {}

    std::vector<TestResult> finish() {
        while (!left_.empty()) {
            const std::size_t before = left_.size();
            playOnce();
            if (left_.size() == before) {
                fail("the game stopped before the first test: {}", stopped_);
            }
        }
        return std::move(results_);
    }

private:
    void playOnce() {
        const fs::path path = cacheFolder() / "runs/tests.log";
        const auto game =
            startProbe(run_.mods, runnerScript(left_), run_.disc, path, modulesOf(files_));
        GameLog log(path, *game, kStartSeconds);
        try {
            while (read(log.nextEvent(), *game)) {
                log.waitUpTo(now_ ? kSilentSeconds : kStartSeconds);
            }
        } catch (const Error& error) {
            stopped_ = error.what();
            if (now_) {
                end(stopped_);
            }
        }
    }

    bool read(const LogEvent& event, const Process& game) {
        if (event.isError) {
            if (now_ && error_.empty()) {
                error_ = event.text;
            }
            return true;
        }
        if (event.text.starts_with(kTestReport)) {
            readTest(parseJson(event.text.substr(kTestReport.size())), game);
        }
        return event.text != "done";
    }

    void readTest(const json& told, const Process& game) {
        const auto kind = told.at("kind").get<std::string>();
        if (kind == "start") {
            now_ = TestResult{.name = left_.front()};
            error_.clear();
        } else if (kind == "say") {
            now_->said.push_back(told.at("text").get<std::string>());
        } else if (kind == "photo") {
            takePhoto(told.at("photo").get<std::string>(), game);
        } else {
            now_->seconds = told.value("seconds", 0.0);
            end(told.value("problem", error_));
        }
    }

    void takePhoto(const std::string& name, const Process& game) {
        if (run_.shots.empty()) {
            return;
        }
        const auto& [file, test] = now_->name;
        const fs::path path = safePath(run_.shots, photoFile(file, test, name));
        const bool compares = error_.empty() && !run_.saved.empty();
        const std::string change = takeTestPhoto(
            game.id(), path, compares ? savedPhoto(run_.saved, file, test, name) : SavedPhoto());
        now_->photos.push_back(path);
        if (error_.empty()) {
            error_ = change;
        }
    }

    void end(const std::string& problem) {
        now_->problem = problem;
        if (see_) {
            see_(*now_);
        }
        results_.push_back(std::move(*now_));
        now_.reset();
        left_.erase(left_.begin());
    }

    std::vector<TestName> left_;
    const std::vector<TestFile>& files_;
    const TestRun& run_;
    const SeeResult& see_;
    std::vector<TestResult> results_;
    std::optional<TestResult> now_;
    std::string error_;
    std::string stopped_;
};

}  // namespace

std::vector<TestFile> readTests(const fs::path& path) {
    if (!fs::is_directory(path)) {
        return {readTest(path)};
    }
    std::vector<fs::path> paths;
    for (const auto& entry : fs::directory_iterator(path)) {
        if (entry.path().extension() == ".luau") {
            paths.push_back(entry.path());
        }
    }
    std::ranges::sort(paths);
    std::vector<TestFile> out;
    std::ranges::transform(paths, std::back_inserter(out), readTest);
    return out;
}

std::vector<TestName> pickTests(const std::vector<TestFile>& files, std::string_view only) {
    std::vector<TestName> out;
    for (const TestFile& file : files) {
        for (const std::string& test : file.tests) {
            if (std::format("{}.{}", file.name, test).find(only) != std::string::npos) {
                out.push_back({file.name, test});
            }
        }
    }
    if (out.empty()) {
        fail("no test is called {}", only);
    }
    return out;
}

std::vector<TestResult> runTests(std::vector<TestName> tests, const std::vector<TestFile>& files,
                                 const TestRun& run, const SeeResult& see) {
    if (!run.shots.empty()) {
        fs::create_directories(run.shots);
    }
    return SuiteRun(std::move(tests), files, run, see).finish();
}

std::string lineOf(const TestResult& result) {
    std::string out = std::format("{} {}.{} {:.1f}s", result.problem.empty() ? "passed" : "FAILED",
                                  result.name.file, result.name.test, result.seconds);
    for (const std::string& text : result.said) {
        out += "\n    " + text;
    }
    return result.problem.empty() ? out : out + "\n    " + result.problem;
}

std::string reportOf(const std::vector<TestResult>& results) {
    json out = json::array();
    for (const TestResult& result : results) {
        json photos = json::array();
        for (const fs::path& photo : result.photos) {
            photos.push_back(photo.generic_string());
        }
        out.push_back({{"file", result.name.file},
                       {"test", result.name.test},
                       {"problem", result.problem},
                       {"seconds", result.seconds},
                       {"said", result.said},
                       {"photos", std::move(photos)}});
    }
    return out.dump(2) + "\n";
}

}  // namespace stagekit::play
