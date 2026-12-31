#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/framework/crash.hpp"
#include "stagekit/framework/script_modules.hpp"
#include "stagekit/link/link_setup.hpp"
#include "stagekit/link/live_game.hpp"
#include "stagekit/link/live_suite.hpp"

namespace stagekit {

class LocalSocket;

namespace link {
class LinkMod;
}  // namespace link

inline constexpr std::string_view kLinkMod = "StagekitLink";

struct TestScript {
    std::string file;
    std::string code;
    std::vector<std::string> tests;
};

class GameLink {
public:
    using Clock = std::chrono::steady_clock;
    using Made = std::function<void(std::optional<std::uint32_t> id)>;
    using Answered = std::function<void(bool failed, const std::string& text)>;

    explicit GameLink(std::uint16_t port = 0);
    ~GameLink();
    GameLink(const GameLink&) = delete;
    GameLink& operator=(const GameLink&) = delete;

    void install(const std::filesystem::path& mods, LinkSetup setup,
                 const std::optional<StartPlace>& start = {});
    void update(Clock::time_point now = Clock::now());

    [[nodiscard]] std::uint16_t port() const;
    [[nodiscard]] bool connected() const { return peer_ != 0; }
    void disconnect();
    [[nodiscard]] bool hasMod(std::string_view id) const;
    [[nodiscard]] const LiveGame& game() const { return game_; }
    [[nodiscard]] const LiveSuite& suite() const { return suite_; }
    [[nodiscard]] unsigned optionsHeard() const { return optionsHeard_; }
    [[nodiscard]] const Doing& doing() const { return doing_; }
    [[nodiscard]] unsigned visits() const { return visits_; }
    [[nodiscard]] std::vector<std::string> takeProblems();

    void go(const StartPlace& place);
    void replaceActor(const LiveActor& actor, Made made = {});
    void addActor(const LiveActor& actor, Made made = {});
    void moveActor(const LiveActor& actor, Made made = {});
    void removeActor(std::uint32_t id, Made made = {});
    void placePlayer(const Vec3& position, std::int16_t angle);
    void setNumber(std::string_view name, unsigned value);
    void setOption(std::string_view id, const OptionValue& value);
    void setItem(unsigned slot, std::uint8_t item);
    void transform();
    void setPoint(const LivePoint& point);
    void setFlag(std::uint16_t flag, bool on);
    void setSwitch(unsigned number, int room, bool on);
    void watch(std::uint32_t id);
    void setField(std::string_view name, std::string_view value);
    void setHour(float hour);
    void aimCamera(const std::optional<CameraPose>& camera);
    void reloadTextures();
    void freeze(bool on);
    void advance();
    void playSound(std::uint32_t number);
    void profile(bool on);
    void runTests(std::string_view script, const std::vector<std::string>& names);
    void runSuite(const std::vector<TestScript>& scripts, const ReadModule& read);
    void stopSuite();
    void record(bool on);
    [[nodiscard]] std::string takeRecording();
    void setScriptValue(std::uint32_t id, std::string_view script, std::string_view name,
                        const OptionValue& value);
    void pauseFlow(std::optional<std::size_t> at);
    void forceFlow(std::size_t first, std::size_t last, Answered answered);
    void tryFlow(std::string_view script, std::string_view method,
                 const std::vector<OptionValue>& given, Answered answered);
    void readMemory(Answered answered);
    void runCode(std::string_view code, Answered answered);

private:
    struct Job {
        std::uint32_t number = 0;
        std::string text;
        Answered answered;
        Clock::time_point sent;
        Clock::time_point firstSent;
    };
    struct Message;
    using Handler = void (GameLink::*)(const Message& message);

    [[nodiscard]] static const std::map<std::string, Handler>& handlers();

    void ask(Message job, Answered answered);
    void ask(Message job, Made made = {});
    void read(std::string_view text, std::uint16_t from, Clock::time_point now);
    void readActors(const Message& message);
    void readText(const Message& message);
    template <typename State>
    void note(std::optional<State>& known, State now);
    void readState(const Message& message);
    void readStatus(const Message& message);
    void readFlags(const Message& message);
    void readFields(const Message& message);
    void readScripts(const Message& message);
    void readFlow(const Message& message);
    void readTests(const Message& message);
    void readSuite(const Message& message);
    void readProfile(const Message& message);
    void readProblem(const Message& message);
    void readDoing(const Message& message);
    void arrive(const Message& message);
    void showSaveOptions();
    void readLooks(std::string_view records);
    void finish(const Message& message);
    void sendJobs(Clock::time_point now);
    void dropLateJobs(Clock::time_point now);
    void restartSession();

    std::unique_ptr<LocalSocket> socket_;
    std::unique_ptr<link::LinkMod> mod_;
    std::string key_;
    std::string session_;
    std::uint16_t peer_ = 0;
    Clock::time_point heard_;
    Clock::time_point greeted_;
    LiveGame game_;
    LiveSuite suite_;
    std::map<std::size_t, std::vector<LiveActor>> parts_;
    std::uint32_t partsOf_ = 0;
    struct Text {
        std::uint32_t number = 0;
        std::map<std::size_t, std::string> parts;
        std::string whole;
    };
    std::map<std::string, Text> texts_;
    Clock::time_point askedOptions_;
    std::deque<Job> jobs_;
    std::uint32_t lastJob_ = 0;
    unsigned visits_ = 0;
    unsigned optionsHeard_ = 0;
    std::vector<std::string> problems_;
    Doing doing_;
};

}  // namespace stagekit
