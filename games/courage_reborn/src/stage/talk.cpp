#include "courage/stage/talk.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <ranges>
#include <set>
#include <span>

#include "courage/embedded.hpp"
#include "courage/stage/mission.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit {

namespace {

using nlohmann::json;

const std::string kTalkRoot = "talk";
constexpr std::array<std::string_view, 6> kLanguages{"us", "uk", "de", "fr", "sp", "it"};
constexpr std::size_t kTalkGroupByte = 0x28;
constexpr std::uint16_t kFirstOwnMessage = 5001;
constexpr std::uint8_t kAnswerVoice = 3;
constexpr std::uint8_t kJump = 9;
constexpr std::uint8_t kChoose = 13;
constexpr std::string_view kAwaitAnswer{"\x1A\x05\0\0\x20", 5};

constexpr std::array<std::pair<std::string_view, TalkKind>, 5> kKinds{{{"say", TalkKind::Say},
                                                                       {"ask", TalkKind::Ask},
                                                                       {"check", TalkKind::Check},
                                                                       {"do", TalkKind::Do},
                                                                       {"go", TalkKind::Go}}};

struct ChoiceStyle {
    std::uint8_t tag = 0;
    std::uint16_t query = 0;
};

struct Check {
    std::string value;
    std::uint16_t query = 0;
    std::size_t results = 2;
    std::vector<std::size_t> yes{0};
    int fixed = 0;
};

struct Action {
    std::string value;
    std::uint8_t event = 0;
    bool pair = false;
};

struct SwitchArea {
    int first = 0;
    std::uint16_t query = 0;
};

constexpr std::array kSwitchAreas{SwitchArea{0, 12}, SwitchArea{0x80, 14}, SwitchArea{0xC0, 16},
                                  SwitchArea{0xE0, 18}};

std::size_t areaOf(int number) {
    const auto next = std::ranges::upper_bound(kSwitchAreas, number, {}, &SwitchArea::first);
    if (next == kSwitchAreas.begin()) {
        fail("there is no switch {}", number);
    }
    return static_cast<std::size_t>(next - kSwitchAreas.begin()) - 1;
}

const json& tables() {
    static const json kTables = json::parse(courage::embedded::kTalk);
    return kTables;
}

const json& row(std::string_view table, const std::string& name) {
    const json& rows = tables().at(table);
    const auto found = std::ranges::find(
        rows, name, [](const json& each) { return each.at("name").get<std::string>(); });
    if (found == rows.end()) {
        fail("a talk uses '{}', which is not one of the {}", name, table);
    }
    return *found;
}

Check checkOf(const std::string& name) {
    const json& in = row("checks", name);
    return {in.value("value", ""), in.value("query", std::uint16_t{0}),
            in.value("results", std::size_t{2}), in.value("yes", std::vector<std::size_t>{0}),
            in.value("fixed", 0)};
}

Action actionOf(const std::string& name) {
    const json& in = row("actions", name);
    return {in.value("value", ""), in.at("event").get<std::uint8_t>(), in.value("pair", false)};
}

std::uint16_t small(int value) {
    if (!std::in_range<std::uint16_t>(value)) {
        fail("{} is too large for a talk", value);
    }
    return static_cast<std::uint16_t>(value);
}

class TalkWriter {
public:
    TalkWriter(MessageFile& file, const std::vector<Talk>& talks) : file_(file) {
        for (const MessageText& message : file.messages) {
            nextId_ = std::max<int>(nextId_, message.id + 1);
        }
        for (const Talk& talk : talks) {
            if (file.flows.contains(talk.number) ||
                !numbers_.emplace(talk.name, talk.number).second) {
                fail("the talk '{}' is there twice", talk.name);
            }
        }
    }

    void add(const Talk& talk) {
        look_ = {.voice = talk.voice, .window = talk.window, .mood = talk.mood};
        file_.flows[talk.number] = steps(talk.steps, kFlowEnd);
    }

private:
    std::uint16_t node(const FlowNode& value) {
        file_.nodes.push_back(value);
        return small(static_cast<int>(file_.nodes.size() - 1));
    }

    std::uint16_t branch(const std::vector<std::uint16_t>& targets) {
        const auto first = small(static_cast<int>(file_.branches.size()));
        file_.branches.insert(file_.branches.end(), targets.begin(), targets.end());
        return first;
    }

    std::uint16_t message(std::string text, std::uint8_t voice, std::uint16_t next) {
        MessageText out = look_;
        out.id = small(nextId_++);
        out.voice = voice;
        out.text = std::move(text);
        file_.messages.push_back(std::move(out));
        const auto index = small(static_cast<int>(file_.messages.size() - 1));
        return node({FlowKind::Message, 0, {index, next, 0}});
    }

    std::uint16_t event(std::uint8_t number, std::array<std::uint16_t, 2> values,
                        std::uint16_t next) {
        return node({FlowKind::Event, number, {branch({next}), values[0], values[1]}});
    }

    std::uint16_t choose(std::uint16_t query, std::uint16_t value,
                         const std::vector<std::uint16_t>& targets) {
        const auto count = static_cast<std::uint8_t>(targets.size());
        return node({FlowKind::Branch, count, {query, value, branch(targets)}});
    }

    std::uint16_t steps(std::span<const TalkStep> list, std::uint16_t next) {
        for (const TalkStep& step : list | std::views::reverse) {
            next = add(step, next);
        }
        return next;
    }

    std::uint16_t add(const TalkStep& step, std::uint16_t next) {
        switch (step.kind) {
            case TalkKind::Say: return message(talkText(step.text), look_.voice, next);
            case TalkKind::Ask: return ask(step, next);
            case TalkKind::Check: return check(step, next);
            case TalkKind::Do: return act(step, next);
            case TalkKind::Go: return go(step);
        }
        return next;
    }

    std::vector<std::uint16_t> starts(const TalkStep& step, std::uint16_t next) {
        std::vector<std::uint16_t> out;
        for (const TalkAnswer& answer : step.answers) {
            out.push_back(steps(answer.steps, next));
        }
        return out;
    }

    std::uint16_t ask(const TalkStep& step, std::uint16_t next) {
        const std::size_t count = step.answers.size();
        if (count != 2 && count != 3) {
            fail("'{}' needs two or three answers", step.text);
        }
        const ChoiceStyle style = count == 2 ? ChoiceStyle{8, 0} : ChoiceStyle{9, 4};
        std::string answers;
        for (char number = 1; const TalkAnswer& answer : step.answers) {
            answers += number == 1 ? "" : "\n";
            answers += {'\x1A', '\x06', '\0', '\0', static_cast<char>(style.tag), number++};
            answers += talkText(answer.text);
        }
        const auto pick = choose(style.query, 0, starts(step, next));
        const auto list = message(std::move(answers), kAnswerVoice, pick);
        const auto question =
            message(talkText(step.text) + std::string(kAwaitAnswer), look_.voice, list);
        return event(kChoose, {0, small(static_cast<int>(count))}, question);
    }

    std::uint16_t check(const TalkStep& step, std::uint16_t next) {
        const Check rule = checkOf(step.name);
        std::vector<std::uint16_t> ways = starts(step, next);
        ways.resize(2, next);
        std::vector targets(rule.results, ways[1]);
        for (const std::size_t result : rule.yes) {
            targets.at(result) = ways[0];
        }
        if (rule.value == "switch") {
            const SwitchArea& area = kSwitchAreas[areaOf(step.value)];
            return choose(area.query, small(step.value - area.first), targets);
        }
        if (rule.value == "mission") {
            return choose(rule.query, missionMark(step.value, step.count), targets);
        }
        return choose(rule.query, small(rule.fixed + step.value), targets);
    }

    std::uint16_t act(const TalkStep& step, std::uint16_t next) {
        const Action rule = actionOf(step.name);
        if (rule.value == "switch") {
            const std::size_t area = areaOf(step.value);
            return event(
                rule.event,
                {small(static_cast<int>(area)), small(step.value - kSwitchAreas[area].first)},
                next);
        }
        if (rule.value == "mission") {
            return event(rule.event, {missionMark(step.value, step.count), 0}, next);
        }
        if (rule.pair) {
            return event(rule.event, {small(step.value), small(step.count)}, next);
        }
        return event(rule.event, {0, small(step.value)}, next);
    }

    std::uint16_t go(const TalkStep& step) {
        const auto found = numbers_.find(step.name);
        if (found == numbers_.end()) {
            fail("a talk goes on with '{}', which is gone", step.name);
        }
        return event(kJump, {0, found->second}, kFlowEnd);
    }

    MessageFile& file_;
    MessageText look_;
    std::map<std::string, std::uint16_t> numbers_;
    int nextId_ = kFirstOwnMessage;
};

std::string messageFile(unsigned group) { return std::format("zel_{:02}.bmg", group); }

std::string groupArchive(std::string_view language, unsigned group) {
    return std::format("res/Msg{}/bmgres{}.arc", language, group);
}

unsigned talkGroup(GameData& game, const std::string& stage) {
    const Layout layout = Layout::read(game.archive(stageArchive(stage)).get("stage.dzs"));
    const Layout::Chunk* settings = layout.find("STAG");
    if (settings == nullptr) {
        fail("{} has no settings", stage);
    }
    return settings->data.at(kTalkGroupByte);
}

Bytes withSpoken(Archive archive, const std::string& name, const Spoken& spoken) {
    MessageFile file = MessageFile::read(archive.get(name));
    addSpoken(file, spoken);
    archive.replace(name, file.write());
    return archive.write();
}

TalkKind kindOf(const std::string& name) {
    const auto found =
        std::ranges::find(kKinds, name, &std::pair<std::string_view, TalkKind>::first);
    if (found == kKinds.end()) {
        fail("a talk has a step called '{}'", name);
    }
    return found->second;
}

TalkStep readStep(const json& in);

std::vector<TalkStep> readSteps(const json& in) {
    std::vector<TalkStep> out;
    std::ranges::transform(in, std::back_inserter(out), readStep);
    return out;
}

TalkStep readStep(const json& in) {
    TalkStep out{.kind = kindOf(in.at("kind").get<std::string>()),
                 .text = in.value("text", ""),
                 .name = in.value("name", ""),
                 .value = in.value("value", 0),
                 .count = in.value("count", 0)};
    for (const json& answer : in.value("answers", json::array())) {
        out.answers.push_back(
            {answer.value("text", ""), readSteps(answer.value("steps", json::array()))});
    }
    return out;
}

}  // namespace

std::vector<Talk> readTalks(std::string_view text) {
    std::vector<Talk> out;
    for (const json& in : parseJson(text)) {
        out.push_back({in.at("name").get<std::string>(), in.at("number").get<std::uint16_t>(),
                       in.value("window", std::uint8_t{0}), in.value("voice", std::uint8_t{0}),
                       in.value("mood", std::uint8_t{0}), readSteps(in.at("steps"))});
    }
    return out;
}

void addSpoken(MessageFile& file, const Spoken& spoken) {
    TalkWriter writer(file, spoken.talks);
    for (const Talk& talk : spoken.talks) {
        writer.add(talk);
    }
    for (const auto& [id, text, voice, mood] : spoken.lines) {
        file.messages.push_back({.id = id, .voice = voice, .mood = mood, .text = talkText(text)});
    }
}

TalkFiles ownTalkFiles(const Spoken& spoken) {
    MessageFile file;
    addSpoken(file, spoken);
    Archive archive(kTalkRoot);
    archive.add(kTalkRoot, messageFile(kOwnTalkGroup), file.write());
    TalkFiles out;
    for (const std::string_view language : kLanguages) {
        out[groupArchive(language, kOwnTalkGroup)] = archive.write();
    }
    return out;
}

TalkFiles gameTalkFiles(GameData& game, const std::vector<std::string>& stages,
                        const Spoken& spoken) {
    std::set<unsigned> groups;
    for (const std::string& stage : stages) {
        groups.insert(talkGroup(game, stage));
    }
    TalkFiles out;
    for (const unsigned group : groups) {
        for (const std::string_view language : kLanguages) {
            const std::string path = groupArchive(language, group);
            if (game.disc().files().contains("/" + path)) {
                out[path] = withSpoken(game.archive("/" + path), messageFile(group), spoken);
            }
        }
    }
    return out;
}

}  // namespace stagekit
