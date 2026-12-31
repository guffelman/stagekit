#include "courage/stage/cutscene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <format>
#include <iterator>
#include <nlohmann/json.hpp>
#include <utility>

#include "stage/angle.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/event_list.hpp"
#include "stagekit/formats/layout.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr std::string_view kLayoutFile = "stage.dzs";
constexpr std::string_view kEventFile = "event_list.dat";
constexpr std::string_view kTriggerTag = "REVT";
constexpr std::size_t kTriggerSize = 0x1C;
constexpr std::size_t kEventNameSize = 13;
constexpr std::uint8_t kEventTrigger = 1;
constexpr std::uint8_t kTriggerPriority = 100;
constexpr std::uint8_t kSkipsWithFade = 5;
constexpr std::string_view kSkippedEnding = "$0";

constexpr float kFrameRate = 30;
constexpr float kFadeFrames = 15;
constexpr int kReturnFrames = 20;
constexpr std::string_view kBars = "CINEMA";
constexpr unsigned kFirstLine = 40000;
constexpr int kShortestPath = 2;
constexpr float kWalkPace = 150;
constexpr float kRunPace = 420;

constexpr std::array<std::pair<std::string_view, Move>, 12> kMoves{
    {{"stand", Move::Stand},
     {"walk", Move::Walk},
     {"run", Move::Run},
     {"place", Move::Place},
     {"hide", Move::Hide},
     {"turn", Move::Turn},
     {"surprise", Move::Surprise},
     {"look_around", Move::LookAround},
     {"look_up", Move::LookUp},
     {"nod", Move::Nod},
     {"crouch", Move::Crouch},
     {"gape", Move::Gape}}};
constexpr int kStrongPose = 1;

std::uint16_t lineNumber(const Cutscene& scene, std::size_t shot) {
    return static_cast<std::uint16_t>(kFirstLine + (scene.number - kFirstCutscene) * kMaxShots +
                                      shot);
}

int frames(float seconds) {
    return std::max(1, static_cast<int>(std::lround(seconds * kFrameRate)));
}

template <typename Value>
std::vector<Value> pathTo(const Value& start, const Value& end) {
    const Value step = (end - start) * (1.0F / 3);
    return {start - step, start + step, end, end};
}

EventCut cameraCut(const Shot& shot) {
    const CameraView& end = shot.to.value_or(shot.from);
    return {"BSPLINE",
            {},
            {{"Eyes", pathTo(shot.from.eye, end.eye)},
             {"Centers", pathTo(shot.from.target, end.target)},
             {"Fovys", pathTo(shot.from.fov, end.fov)},
             {"Timer", std::max(kShortestPath, frames(shot.seconds))},
             {"Trim", std::string(kBars)}}};
}

EventCut behindLink() {
    return {"FIXEDFRM",
            {},
            {{"RelActor", std::string("@PLAYER")},
             {"RelUseMask", std::string("oo")},
             {"Eye", Vec3{0, 60, -450}},
             {"Center", Vec3{0, 0, 0}},
             {"Fovy", 60.0F},
             {"Timer", kReturnFrames}}};
}

EventCut linkCut(const Act& link) {
    const EventValue place{"pos", link.position};
    switch (link.move) {
        case Move::Walk: return {"002n_walk", {}, {place}};
        case Move::Run: return {"003n_dash", {}, {place}};
        case Move::Place: return {"004init_wait", {}, {place, {"angle", int{toAngle(link.yaw)}}}};
        case Move::Turn: return {"005turn", {}, {{"angle", int{toAngle(link.yaw)}}}};
        case Move::Surprise: return {"020surprise", {}, {{"prm0", kStrongPose}}};
        case Move::LookAround: return {"020look", {}, {}};
        case Move::LookUp: return {"047look_up", {}, {}};
        case Move::Nod: return {"060nod", {}, {{"prm0", kStrongPose}}};
        case Move::Crouch: return {"064crouch", {}, {}};
        case Move::Stand:
        case Move::Gape:
        case Move::Hide: break;
    }
    return {"001n_wait", {}, {}};
}

bool travels(const Act& act) {
    return act.move == Move::Walk || act.move == Move::Run || act.move == Move::Place;
}

bool isLinkOnly(Move move) { return move >= Move::Turn; }

bool hasCast(const Cutscene& scene) {
    return std::ranges::any_of(scene.shots, [](const Shot& shot) {
        return !shot.cast.empty() || !shot.signal.empty() || !shot.cues.empty() ||
               isLinkOnly(shot.link.move);
    });
}

EventCut lastPlace(const Cutscene& scene) {
    const auto moves = [](const Shot& shot) { return travels(shot.link); };
    const auto last = std::find_if(scene.shots.rbegin(), scene.shots.rend(), moves);
    if (last == scene.shots.rend()) {
        return linkCut({});
    }
    EventCut out = linkCut({Move::Place, last->link.position, last->link.yaw});
    if (last->link.move != Move::Place) {
        out.values.pop_back();
    }
    return out;
}

EventCut changes(EventCut cut, const Shot& shot) {
    if (shot.flag) {
        cut.values.push_back({"EventFlag", *shot.flag});
    }
    if (shot.switchOn) {
        cut.values.push_back({"SwitchBit", *shot.switchOn});
    }
    return cut;
}

EventCut fade(float rate) { return {"FADE", {}, {{"Rate", rate}}}; }

class SceneWriter {
public:
    explicit SceneWriter(const Cutscene& scene) : scene_(scene) {}

    [[nodiscard]] GameEvent played() {
        for (const Shot& shot : scene_.shots) {
            add(shot);
        }
        finish();
        return take(eventName(scene_));
    }

    [[nodiscard]] GameEvent skipped() {
        add(Message, {"WAIT", {}, {}});
        add(Link, lastPlace(scene_));
        add(Camera, behindLink());
        for (const Shot& shot : scene_.shots) {
            done_ = {add(Director, changes({"WAIT", {}, {}}, shot))};
        }
        hidden_ = true;
        dark_ = true;
        finish();
        return take(eventName(scene_) + std::string(kSkippedEnding));
    }

private:
    enum Part : std::size_t { Camera, Link, Director, Message, Cast, PartCount };

    GameEvent take(std::string name) {
        std::vector<EventStaff> staff(std::make_move_iterator(staff_.begin()),
                                      std::make_move_iterator(staff_.end()));
        if (staff.back().cuts.empty()) {
            staff.pop_back();
        }
        return {std::move(name), std::move(staff), std::move(done_)};
    }

    CutId add(Part part, EventCut cut) {
        std::vector<EventCut>& cuts = staff_[part].cuts;
        cut.after = done_;
        cuts.push_back(std::move(cut));
        return {part, cuts.size() - 1};
    }

    void add(const Shot& shot) {
        std::vector<CutId> done{add(Camera, cameraCut(shot))};
        add(Link, linkCut(shot.link));
        const auto at = static_cast<std::size_t>(&shot - scene_.shots.data());
        if (hasCast(scene_)) {
            add(Cast, {std::to_string(at), {}, {}});
        }
        const bool hides = shot.link.move == Move::Hide;
        if (hides != hidden_) {
            hidden_ = hides;
            add(Director, {hides ? "PLAYER_NODRAW" : "PLAYER_DRAW", {}, {}});
        }
        add(Director, changes(shot.fadeIn ? fade(-kFadeFrames) : EventCut{"WAIT", {}, {}}, shot));
        if (shot.text.empty()) {
            add(Message, {"WAIT", {}, {}});
        } else {
            done.push_back(add(Message, {"SHOW", {}, {{"msgNo", int{lineNumber(scene_, at)}}}}));
        }
        done_ = std::move(done);
        dark_ = shot.fadeOut;
        if (dark_) {
            done_ = {add(Director, fade(kFadeFrames))};
        }
    }

    void finish() {
        if (hidden_ && !scene_.next) {
            done_ = {add(Director, {"PLAYER_DRAW", {}, {}})};
        }
        if (scene_.next) {
            const Exit& next = *scene_.next;
            done_ = {add(Director, {"NEXT",
                                    {},
                                    {{"Stage", next.stage},
                                     {"RoomNo", static_cast<int>(next.room)},
                                     {"StartCode", static_cast<int>(next.spawn)},
                                     {"Layer", -1}}})};
        } else if (dark_) {
            const CutId camera = add(Camera, behindLink());
            done_ = {camera, add(Director, fade(-kFadeFrames))};
        }
    }

    const Cutscene& scene_;
    std::array<EventStaff, PartCount> staff_{{{"CAMERA", StaffKind::Camera, {}},
                                              {"Link", StaffKind::Actor, {}},
                                              {"DIRECTOR", StaffKind::Director, {}},
                                              {"MESSAGE", StaffKind::Message, {}},
                                              {"CAST", StaffKind::Actor, {}}}};
    std::vector<CutId> done_;
    bool hidden_ = false;
    bool dark_ = false;
};

void addTrigger(Writer& out, const Cutscene& scene) {
    out.put<std::uint8_t>(kEventTrigger);
    out.fill(3);
    out.put<std::uint8_t>(scene.number);
    out.put<std::uint8_t>(0xFF);
    out.put<std::uint8_t>(kTriggerPriority);
    out.put<std::uint8_t>(0xFF);
    out.put<std::uint8_t>(kSkipsWithFade);
    out.fill(3, 0xFF);
    out.put<std::uint8_t>(0);
    out.putFixedText(eventName(scene), kEventNameSize);
    out.fill(2, 0xFF);
}

Bytes withTriggers(ByteView before, const std::vector<Cutscene>& scenes) {
    const Layout stage = Layout::read(before);
    Layout out;
    Writer triggers;
    std::uint32_t count = 0;
    for (const Layout::Chunk& chunk : stage.chunks()) {
        if (chunk.tag == kTriggerTag) {
            count = chunk.count;
            triggers.putBytes(Reader(chunk.data).slice(0, count * kTriggerSize));
        } else if (chunk.tag != kRoomTag) {
            out.add(chunk.tag, chunk.count, chunk.data);
        }
    }
    for (const Cutscene& scene : scenes) {
        addTrigger(triggers, scene);
        ++count;
    }
    out.setRooms(readRooms(before));
    out.add(kTriggerTag, count, triggers.take());
    return out.write();
}

Vec3 readPoint(const json& in) {
    return {in.at(0).get<float>(), in.at(1).get<float>(), in.at(2).get<float>()};
}

CameraView readView(const json& in) {
    return {readPoint(in.at("eye")), readPoint(in.at("target")), in.value("fov", 50.0F)};
}

template <typename T>
std::optional<T> readOptional(const json& in, const std::string& key) {
    return in.contains(key) ? std::optional(in.at(key).get<T>()) : std::nullopt;
}

Act readAct(const json& in) {
    const auto name = in.at("move").get<std::string>();
    const auto move = std::ranges::find(kMoves, name, &decltype(kMoves)::value_type::first);
    if (move == kMoves.end()) {
        fail("nobody can '{}' in a cutscene", name);
    }
    return {move->second, in.contains("position") ? readPoint(in.at("position")) : Vec3{},
            in.value("yaw", 0.0F)};
}

CastPart readPart(const json& in) {
    CastPart out{in.at("actor").get<std::string>(), readPoint(in.at("home")), readAct(in),
                 std::nullopt};
    if (isLinkOnly(out.act.move)) {
        fail("only Link can '{}' in a cutscene", in.at("move").get<std::string>());
    }
    if (in.contains("clip")) {
        const json& clip = in.at("clip");
        out.clip = {clip.at("archive").get<std::string>(), clip.at("file").get<std::string>(),
                    clip.at("entry").get<std::size_t>(), clip.value("loops", true)};
    }
    return out;
}

Cue readCue(const json& in) {
    Cue out{in.at("name").get<std::string>(), in.value("at", 0.0F),
            in.value("values", json::object()).dump()};
    if (out.name.find('/') == std::string::npos) {
        fail("the cue '{}' has to name its plugin, such as my_plugin/wave", out.name);
    }
    return out;
}

Shot readShot(const json& in) {
    Shot out{.from = readView(in.at("from")),
             .seconds = in.value("seconds", 3.0F),
             .text = in.value("text", ""),
             .voice = in.value("voice", std::uint8_t{0}),
             .mood = in.value("mood", std::uint8_t{0}),
             .fadeIn = in.value("fadeIn", false),
             .fadeOut = in.value("fadeOut", false),
             .flag = readOptional<int>(in, "flag"),
             .switchOn = readOptional<int>(in, "switch"),
             .signal = in.value("signal", "")};
    if (in.contains("to")) {
        out.to = readView(in.at("to"));
    }
    if (in.contains("link")) {
        out.link = readAct(in.at("link"));
    }
    std::ranges::transform(in.value("cast", json::array()), std::back_inserter(out.cast), readPart);
    std::ranges::transform(in.value("cues", json::array()), std::back_inserter(out.cues), readCue);
    return out;
}

json toJson(const Vec3& point) { return {point.x, point.y, point.z}; }

json toJson(const CastPart& part) {
    const auto& [move, position, yaw] = part.act;
    json out{
        {"actor", part.actor},
        {"home", toJson(part.home)},
        {"move", std::ranges::find(kMoves, move, &decltype(kMoves)::value_type::second)->first}};
    if (travels(part.act)) {
        out["position"] = toJson(position);
        out["angle"] = toAngle(yaw);
    }
    if (const float pace = paceOf(move); pace > 0) {
        out["pace"] = pace;
    }
    if (part.clip) {
        const auto& [archive, file, entry, loops] = *part.clip;
        out["clip"] = {{"archive", std::filesystem::path(archive).stem().string()},
                       {"entry", entry},
                       {"loops", loops}};
    }
    return out;
}

Exit readNext(const json& in) {
    return {in.at("stage").get<std::string>(), in.value("room", 0U), in.value("spawn", 0U)};
}

void check(const Cutscene& scene) {
    if (scene.number < kFirstCutscene || scene.number >= kFirstCutscene + kMaxCutscenes) {
        fail("the cutscene '{}' has the number {}, which is not free", scene.name, scene.number);
    }
    if (scene.shots.empty() || scene.shots.size() > kMaxShots) {
        fail("the cutscene '{}' needs 1 to {} shots", scene.name, kMaxShots);
    }
    if (scene.next) {
        checkStageName(scene.next->stage);
    }
}

}  // namespace

std::vector<Cutscene> readCutscenes(std::string_view text) {
    std::vector<Cutscene> out;
    for (const json& in : parseJson(text)) {
        Cutscene& scene = out.emplace_back(Cutscene{in.at("name").get<std::string>(),
                                                    in.at("stage").get<std::string>(),
                                                    in.at("number").get<unsigned>(),
                                                    {},
                                                    {}});
        std::ranges::transform(in.at("shots"), std::back_inserter(scene.shots), readShot);
        if (in.contains("next")) {
            scene.next = readNext(in.at("next"));
        }
        check(scene);
    }
    return out;
}

std::string eventName(const Cutscene& scene) { return std::format("OWN_{}", scene.number); }

float paceOf(Move move) {
    switch (move) {
        case Move::Walk: return kWalkPace;
        case Move::Run: return kRunPace;
        default: return 0;
    }
}

std::set<std::string> cueNames(const std::vector<Cutscene>& scenes) {
    std::set<std::string> out;
    for (const Cutscene& scene : scenes) {
        for (const Shot& shot : scene.shots) {
            std::ranges::transform(shot.cues, std::inserter(out, out.end()), &Cue::name);
        }
    }
    return out;
}

std::string castFile(const std::vector<Cutscene>& scenes) {
    json out;
    for (const Cutscene& scene : scenes) {
        if (!hasCast(scene)) {
            continue;
        }
        json& shots = out[eventName(scene)] = json::array();
        for (const Shot& shot : scene.shots) {
            json& cast = shots.emplace_back(json::array());
            std::ranges::transform(shot.cast, std::back_inserter(cast),
                                   [](const CastPart& part) { return toJson(part); });
            if (!shot.signal.empty()) {
                cast.push_back({{"signal", shot.signal}});
            }
            for (const Cue& cue : shot.cues) {
                cast.push_back(
                    {{"cue", cue.name}, {"at", cue.at}, {"values", parseJson(cue.values)}});
            }
            if (shot.link.move == Move::Gape) {
                cast.push_back({{"gapes", true}});
            }
        }
    }
    return out.is_null() ? "" : out.dump();
}

std::vector<SpokenLine> spokenLines(const std::vector<Cutscene>& scenes) {
    std::vector<SpokenLine> out;
    for (const Cutscene& scene : scenes) {
        for (std::size_t shot = 0; shot < scene.shots.size(); ++shot) {
            if (const Shot& said = scene.shots[shot]; !said.text.empty()) {
                out.push_back({lineNumber(scene, shot), said.text, said.voice, said.mood});
            }
        }
    }
    return out;
}

Bytes withCutscenes(ByteView stageArchive, const std::vector<Cutscene>& scenes) {
    Archive archive = Archive::read(stageArchive);
    archive.replace(kLayoutFile, withTriggers(archive.get(kLayoutFile), scenes));
    std::vector<GameEvent> events;
    for (const Cutscene& scene : scenes) {
        events.push_back(SceneWriter(scene).played());
        events.push_back(SceneWriter(scene).skipped());
    }
    if (const Bytes* before = archive.find(kEventFile)) {
        archive.replace(kEventFile, addEvents(*before, events));
    } else {
        archive.add("evt", std::string(kEventFile), addEvents({}, events));
    }
    return archive.write();
}

}  // namespace stagekit
