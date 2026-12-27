#include "play/probe.hpp"

#include <fstream>
#include <thread>

#include "courage/embedded.hpp"
#include "courage/stage/mod.hpp"
#include "play/game_home.hpp"
#include "port/crash_file.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::play {
namespace {

constexpr const char* kProbeMod = "StagekitProbe";
constexpr std::string_view kReportPrefix = "probe ";
constexpr std::string_view kFailPrefix = "fail ";
constexpr std::string_view kRefused = " was not loaded: ";
constexpr auto kPoll = std::chrono::milliseconds(100);

GameHome testHome() { return GameHome(cacheFolder() / "test_home"); }

bool contains(const std::string& line, std::string_view text) {
    return line.find(text) != std::string::npos;
}

bool isScriptError(const std::string& line) {
    return contains(line, "[string \"") ||
           (contains(line, "[luau]") && (contains(line, "error") || contains(line, "failed")));
}

}  // namespace

GameLog::GameLog(std::filesystem::path path, Process& game, int timeout)
    : path_(std::move(path)),
      game_(game),
      deadline_(std::chrono::steady_clock::now() + std::chrono::seconds(timeout)) {}

std::string GameLog::nextReport() {
    const LogEvent event = nextEvent();
    if (event.isError) {
        fail("{}", event.text);
    }
    return event.text;
}

LogEvent GameLog::nextEvent() {
    for (;;) {
        const std::string line = nextLine();
        if (contains(line, kRefused) || isScriptError(line)) {
            return {line, true};
        }
        if (const std::size_t at = line.find(kReportPrefix); at != std::string::npos) {
            const std::string report = line.substr(at + kReportPrefix.size());
            if (report.starts_with(kFailPrefix)) {
                fail("the game stopped: {}", report.substr(kFailPrefix.size()));
            }
            return {report, false};
        }
    }
}

void GameLog::waitUpTo(int seconds) {
    deadline_ = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
}

std::string GameLog::nextLine() {
    while (std::chrono::steady_clock::now() < deadline_) {
        if (const std::size_t end = pending_.find('\n'); end != std::string::npos) {
            const std::string out = pending_.substr(0, end);
            pending_.erase(0, end + 1);
            return out;
        }
        const auto code = game_.exitCode();
        if (readMore()) {
            continue;
        }
        checkCrash();
        if (code) {
            fail("the game exited with code {}, see {}", *code, path_.string());
        }
        std::this_thread::sleep_for(kPoll);
    }
    fail("timed out, see {}", path_.string());
}

void GameLog::checkCrash() const {
    if (const auto crash = testHome().findCrash(started_)) {
        fail("{}, the report is {}", courage::explainCrash(*crash, {}), crash->file.string());
    }
}

bool GameLog::readMore() {
    std::ifstream stream(path_, std::ios::binary);
    stream.seekg(offset_);
    const std::string more{std::istreambuf_iterator<char>(stream),
                           std::istreambuf_iterator<char>()};
    offset_ += static_cast<std::streamoff>(more.size());
    pending_ += more;
    return !more.empty();
}

std::string luaPoint(const Vec3& point) {
    return std::format("{{ x = {}, y = {}, z = {} }}", point.x, point.y, point.z);
}

std::unique_ptr<Process> startProbe(const std::vector<std::filesystem::path>& mods,
                                    std::string_view script, const std::filesystem::path& disc,
                                    const std::filesystem::path& log,
                                    const std::map<std::string, std::string>& modules) {
    const GameHome home = testHome();
    std::filesystem::remove_all(home.mods());
    for (const std::filesystem::path& mod : mods) {
        home.install(mod);
    }
    std::string text(courage::embedded::kPreludeScript);
    text += script;
    replaceAll(text, "@mod@", std::format("\"{}\"", kProbeMod));
    writeText(home.mods() / kProbeMod / "main.luau", text);
    writeText(home.mods() / kProbeMod / "mod.json", modJson({.id = kProbeMod, .name = kProbeMod}));
    for (const auto& [name, code] : modules) {
        writeText(safePath(home.mods() / kProbeMod, name + ".luau"), code);
    }
    home.makeUnattended();
    return home.start(disc, log, GameHome::quietEnvironment());
}

}  // namespace stagekit::play
