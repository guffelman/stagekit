#include "stagekit/link/game_link.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <nlohmann/json.hpp>
#include <random>
#include <utility>

#include "link/link_mod.hpp"
#include "link/messages.hpp"
#include "stagekit/framework/option_json.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/json_text.hpp"
#include "utility/local_socket.hpp"

namespace stagekit {
namespace {

using link::toJson;
using nlohmann::json;

constexpr std::chrono::seconds kSilence{3};
constexpr std::chrono::seconds kSilenceInTests{60};
constexpr std::chrono::seconds kLongestAnswer{10};
constexpr std::chrono::seconds kGreetEvery{1};
constexpr std::chrono::milliseconds kAskAgain{150};
constexpr std::chrono::seconds kAskOptionsAgain{5};

std::string randomKey() {
    std::random_device random;
    return std::format("{:08x}{:08x}{:08x}{:08x}", random(), random(), random(), random());
}

}  // namespace

struct GameLink::Message {
    json body;
};

GameLink::GameLink(std::uint16_t port)
    : socket_(std::make_unique<LocalSocket>(port)),
      mod_(std::make_unique<link::LinkMod>()),
      key_(randomKey()),
      session_(randomKey()) {}

GameLink::~GameLink() = default;

std::uint16_t GameLink::port() const { return socket_->port(); }

void GameLink::install(const std::filesystem::path& mods, LinkSetup setup,
                       const std::optional<StartPlace>& start) {
    disconnect();
    key_ = randomKey();
    *mod_ = link::LinkMod(mods, std::move(setup));
    mod_->write(port(), key_, start);
    doing_ = {};
}

bool GameLink::hasMod(std::string_view id) const { return mod_->isBeside(id); }

void GameLink::update(Clock::time_point now) {
    while (const std::optional<Packet> packet = socket_->receive()) {
        read(packet->text, packet->from, now);
    }
    if (connected() && now - heard_ > (suite_.running() ? kSilenceInTests : kSilence)) {
        disconnect();
    }
    if (connected()) {
        dropLateJobs(now);
        sendJobs(now);
    }
}

void GameLink::read(std::string_view text, std::uint16_t from, Clock::time_point now) {
    if (text.starts_with(key_)) {
        if (from == peer_) {
            readLooks(text.substr(key_.size()));
        }
        return;
    }
    try {
        const Message message{parseJson(text)};
        if (message.body.at("key") != key_) {
            return;
        }
        if (from != peer_) {
            disconnect();
            peer_ = from;
        }
        heard_ = now;
        const auto handler = handlers().find(message.body.at("kind").get<std::string>());
        if (handler != handlers().end()) {
            (this->*handler->second)(message);
        }
    } catch (const json::exception& error) {
        problems_.push_back(std::format("the game sent something unreadable: {}", error.what()));
    }
}

const std::map<std::string, GameLink::Handler>& GameLink::handlers() {
    static const std::map<std::string, Handler> all{
        {"actors", &GameLink::readActors},   {"arrived", &GameLink::arrive},
        {"doing", &GameLink::readDoing},     {"done", &GameLink::finish},
        {"failed", &GameLink::finish},       {"fields", &GameLink::readFields},
        {"flags", &GameLink::readFlags},     {"flow", &GameLink::readFlow},
        {"player", &GameLink::readStatus},   {"problem", &GameLink::readProblem},
        {"profile", &GameLink::readProfile}, {"scripts", &GameLink::readScripts},
        {"state", &GameLink::readState},     {"tests", &GameLink::readTests},
        {"text", &GameLink::readText},       {"suite", &GameLink::readSuite},
    };
    return all;
}

void GameLink::readState(const Message& message) { link::readState(message.body, game_); }

void GameLink::readFlags(const Message& message) {
    note(game_.flags, link::readFlags(message.body));
}

void GameLink::readFields(const Message& message) {
    note(game_.fields, link::readFields(message.body, game_.fields));
}

void GameLink::readScripts(const Message& message) {
    note(game_.scripts, link::readScripts(message.body));
}

void GameLink::readFlow(const Message& message) {
    LiveFlow now = link::readFlow(message.body, game_.flow);
    if (game_.flow != now) {
        game_.flow = std::move(now);
        ++game_.flowHeard;
    }
}

void GameLink::readTests(const Message& message) {
    note(game_.tests, link::readTests(message.body));
}

void GameLink::readSuite(const Message& message) { suite_.hear(link::readSuite(message.body)); }

void GameLink::readProfile(const Message& message) {
    game_.profile = link::readProfile(message.body);
    ++game_.profilesHeard;
}

void GameLink::readProblem(const Message& message) {
    problems_.push_back(message.body.at("text").get<std::string>());
}

void GameLink::readDoing(const Message& message) {
    doing_.script = message.body.value("script", doing_.script);
    doing_.file = message.body.value("file", doing_.file);
}

void GameLink::arrive(const Message&) {
    ++visits_;
    game_.player.reset();
    game_.actors.clear();
    game_.poses.clear();
}

template <typename State>
void GameLink::note(std::optional<State>& known, State now) {
    if (known != now) {
        known = std::move(now);
        ++game_.stateHeard;
    }
}

void GameLink::readStatus(const Message& message) {
    note(game_.status, link::readStatus(message.body));
    showSaveOptions();
    if (!game_.options && heard_ - askedOptions_ > kAskOptionsAgain) {
        askedOptions_ = heard_;
        ask({{{"what", "settings"}}});
    }
}

void GameLink::readText(const Message& message) {
    Text& text = texts_[message.body.at("name").get<std::string>()];
    if (const auto number = message.body.at("number").get<std::uint32_t>(); number != text.number) {
        text = {.number = number, .whole = std::move(text.whole)};
    }
    message.body.at("text").get_to(text.parts[message.body.at("part").get<std::size_t>()]);
    if (text.parts.size() < message.body.at("parts").get<std::size_t>()) {
        return;
    }
    text.whole.clear();
    for (const auto& [index, part] : std::exchange(text.parts, {})) {
        text.whole += part;
    }
    const std::string& menu = texts_["settings"].whole;
    const std::string& values = texts_["settingValues"].whole;
    if (!menu.empty() && !values.empty()) {
        game_.options = mod_->setup().readOptions(menu, values);
        ++optionsHeard_;
        showSaveOptions();
    }
}

void GameLink::showSaveOptions() {
    if (!game_.options || !game_.status) {
        return;
    }
    for (const auto& [name, value] : game_.status->numbers) {
        if (Option* option = findOption(*game_.options, std::format("{}{}", kSaveOption, name))) {
            const OptionValue now = std::holds_alternative<bool>(option->value)
                                        ? OptionValue(value != 0)
                                        : OptionValue(static_cast<double>(value));
            if (std::exchange(option->value, now) != now) {
                ++optionsHeard_;
            }
        }
    }
}

void GameLink::readActors(const Message& message) {
    const auto number = message.body.at("number").get<std::uint32_t>();
    if (number != partsOf_) {
        partsOf_ = number;
        parts_.clear();
    }
    std::vector<LiveActor>& part = parts_[message.body.at("part").get<std::size_t>()];
    part.clear();
    for (const json& item : message.body.at("list")) {
        const auto id = item.at(0).get<std::uint32_t>();
        const auto known = std::ranges::find(game_.actors, id, &LiveActor::id);
        const bool isKnown = known != game_.actors.end();
        if (isKnown || link::describesActor(item)) {
            link::readActor(item, part.emplace_back(isKnown ? *known : LiveActor{}));
        }
    }
    if (parts_.size() < message.body.at("parts").get<std::size_t>()) {
        return;
    }
    ++game_.actorsHeard;
    game_.actors.clear();
    for (auto& [index, actors] : std::exchange(parts_, {})) {
        std::ranges::move(actors, std::back_inserter(game_.actors));
    }
    std::erase_if(game_.poses, [&](const auto& look) {
        return !(game_.player && game_.player->id == look.first) &&
               std::ranges::find(game_.actors, look.first, &LiveActor::id) == game_.actors.end();
    });
}

void GameLink::readLooks(std::string_view records) {
    while (!records.empty()) {
        link::Look heard = link::takeLook(records);
        auto& look = game_.poses[heard.actor];
        const bool continues = look && look->frame == heard.frame;
        auto next = continues ? std::make_shared<LivePose>(*look) : std::make_shared<LivePose>();
        next->frame = heard.frame;
        next->models.push_back(std::move(heard.model));
        look = std::move(next);
    }
}

void GameLink::finish(const Message& message) {
    if (message.body.at("session") != session_) {
        return;
    }
    const auto number = message.body.at("job").get<std::uint32_t>();
    const auto found = std::ranges::find(jobs_, number, &Job::number);
    if (found == jobs_.end()) {
        return;
    }
    const Answered answered = std::move(found->answered);
    jobs_.erase(found);
    answered(message.body.at("kind") == "failed", message.body.value("result", ""));
}

void GameLink::sendJobs(Clock::time_point now) {
    if (now - greeted_ >= kGreetEvery) {
        greeted_ = now;
        socket_->send(json{{"key", key_}, {"session", session_}}.dump(), peer_);
    }
    for (Job& job : jobs_) {
        if (job.firstSent == Clock::time_point{}) {
            job.firstSent = now;
        }
        if (now - job.sent >= kAskAgain) {
            job.sent = now;
            socket_->send(job.text, peer_);
        }
    }
}

void GameLink::dropLateJobs(Clock::time_point now) {
    const auto longest = suite_.running() ? kSilenceInTests : kLongestAnswer;
    if (jobs_.empty() || jobs_.front().firstSent == Clock::time_point{} ||
        now - jobs_.front().firstSent <= longest) {
        return;
    }
    problems_.emplace_back("the game did not answer, it may have made the change anyway");
    restartSession();
}

void GameLink::ask(Message job, Made made) {
    ask(std::move(job), [this, made = std::move(made)](bool failed, const std::string& result) {
        std::uint32_t id = 0;
        std::from_chars(result.data(), result.data() + result.size(), id);
        if (failed && !result.empty()) {
            problems_.push_back(result);
        }
        if (made) {
            made(failed || id == 0 ? std::nullopt : std::optional(id));
        }
    });
}

void GameLink::ask(Message job, Answered answered) {
    job.body["key"] = key_;
    job.body["session"] = session_;
    job.body["job"] = ++lastJob_;
    jobs_.push_back({lastJob_, job.body.dump(), std::move(answered), {}, {}});
}

void GameLink::restartSession() {
    greeted_ = {};
    session_ = randomKey();
    lastJob_ = 0;
    for (const Job& job : std::exchange(jobs_, {})) {
        job.answered(true, "");
    }
}

void GameLink::disconnect() {
    peer_ = 0;
    parts_.clear();
    texts_.clear();
    askedOptions_ = {};
    game_ = {};
    suite_.stop("the game stopped during this test");
    restartSession();
}

std::vector<std::string> GameLink::takeProblems() { return std::exchange(problems_, {}); }

void GameLink::go(const StartPlace& place) {
    json job = toJson(place);
    job["what"] = "go";
    ask({std::move(job)});
}

void GameLink::replaceActor(const LiveActor& actor, Made made) {
    json job = toJson(actor);
    job["what"] = "replace";
    job["id"] = actor.id;
    ask({std::move(job)}, std::move(made));
}

void GameLink::addActor(const LiveActor& actor, Made made) {
    json job = toJson(actor);
    job["what"] = "add";
    ask({std::move(job)}, std::move(made));
}

void GameLink::moveActor(const LiveActor& actor, Made made) {
    json job = toJson(actor);
    job["what"] = "move";
    job["id"] = actor.id;
    ask({std::move(job)}, std::move(made));
}

void GameLink::removeActor(std::uint32_t id, Made made) {
    ask({{{"what", "remove"}, {"id", id}}}, std::move(made));
}

void GameLink::placePlayer(const Vec3& position, std::int16_t angle) {
    ask({{{"what", "link"}, {"position", toJson(position)}, {"angle", angle}}});
}

void GameLink::setNumber(std::string_view name, unsigned value) {
    ask({{{"what", "number"}, {"name", name}, {"value", value}}});
}

void GameLink::setOption(std::string_view id, const OptionValue& value) {
    const json written = optionToJson(value);
    if (id.starts_with(kSaveOption)) {
        setNumber(id.substr(kSaveOption.size()),
                  written.is_boolean() ? written.get<bool>() : written.get<unsigned>());
        return;
    }
    ask({{{"what", "setting"}, {"id", id}, {"value", written}}});
}

void GameLink::setItem(unsigned slot, std::uint8_t item) {
    ask({{{"what", "item"}, {"slot", slot}, {"item", item}}});
}

void GameLink::transform() { ask({{{"what", "transform"}}}); }

void GameLink::setPoint(const LivePoint& point) {
    json job = toJson(point);
    job["what"] = "point";
    ask({std::move(job)});
}

void GameLink::setFlag(std::uint16_t flag, bool on) {
    ask({{{"what", "flag"}, {"flag", flag}, {"on", on}}});
}

void GameLink::setSwitch(unsigned number, int room, bool on) {
    ask({{{"what", "switch"}, {"number", number}, {"room", room}, {"on", on}}});
}

void GameLink::watch(std::uint32_t id) {
    game_.fields.reset();
    game_.scripts.reset();
    ++game_.stateHeard;
    ask({{{"what", "watch"}, {"id", id}}});
}

void GameLink::setField(std::string_view name, std::string_view value) {
    ask({{{"what", "field"}, {"name", name}, {"value", value}}});
}

void GameLink::setHour(float hour) { ask({{{"what", "time"}, {"time", hour * kDegreesPerHour}}}); }

void GameLink::aimCamera(const std::optional<CameraPose>& camera) {
    json job{{"what", "camera"}};
    if (camera) {
        job["eye"] = toJson(camera->eye);
        job["target"] = toJson(camera->target);
        job["fovy"] = camera->fovY;
    }
    ask({std::move(job)});
}

void GameLink::pauseFlow(std::optional<std::size_t> at) {
    json job{{"what", "flowPause"}};
    if (at) {
        job["at"] = *at;
    }
    ask({std::move(job)});
}

void GameLink::forceFlow(std::size_t first, std::size_t last, Answered answered) {
    ask({{{"what", "flowForce"}, {"first", first}, {"last", last}}}, std::move(answered));
}

void GameLink::tryFlow(std::string_view script, std::string_view method,
                       const std::vector<OptionValue>& given, Answered answered) {
    json job{{"what", "flowTry"}, {"script", script}, {"method", method}};
    for (const OptionValue& value : given) {
        job["given"].push_back(optionToJson(value));
    }
    ask({std::move(job)}, std::move(answered));
}

void GameLink::readMemory(Answered answered) { ask({{{"what", "memory"}}}, std::move(answered)); }

void GameLink::runCode(std::string_view code, Answered answered) {
    ask({{{"what", "run"}, {"name", mod_->writeCommand(code)}}},
        [answered = std::move(answered)](bool failed, const std::string& text) {
            answered(failed, failed && text.empty() ? "the game stopped answering" : text);
        });
}

void GameLink::reloadTextures() { ask({{{"what", "textures"}}}); }

void GameLink::freeze(bool on) { ask({{{"what", "freeze"}, {"on", on}}}); }

void GameLink::advance() { ask({{{"what", "advance"}}}); }

void GameLink::playSound(std::uint32_t number) { ask({{{"what", "sound"}, {"number", number}}}); }

void GameLink::profile(bool on) { ask({{{"what", "profile"}, {"on", on}}}); }

void GameLink::runTests(std::string_view script, const std::vector<std::string>& names) {
    ask({{{"what", "test"}, {"script", script}, {"names", names}}});
}

void GameLink::runSuite(const std::vector<TestScript>& scripts, const ReadModule& read) {
    const std::string list = mod_->writeTests(scripts, read);
    std::vector<SuiteTest> tests;
    for (const TestScript& script : scripts) {
        for (const std::string& name : script.tests) {
            tests.push_back({.file = script.file, .name = name});
        }
    }
    ask({{{"what", "suite"}, {"number", suite_.begin(std::move(tests))}, {"list", list}}});
}

void GameLink::record(bool on) { ask({{{"what", on ? "record" : "stopRecord"}}}); }

std::string GameLink::takeRecording() { return std::exchange(texts_["recording"].whole, {}); }

void GameLink::stopSuite() {
    suite_.stop("stopped");
    ask({{{"what", "stopSuite"}}});
}

void GameLink::setScriptValue(std::uint32_t id, std::string_view script, std::string_view name,
                              const OptionValue& value) {
    ask({{{"what", "scriptValue"},
          {"id", id},
          {"script", script},
          {"name", name},
          {"value", optionToJson(value)}}});
}

}  // namespace stagekit
