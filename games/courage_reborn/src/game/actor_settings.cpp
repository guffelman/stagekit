#include "courage/game/actor_settings.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <optional>

#include "courage/embedded.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

ActorWord readWord(const std::string& name) {
    static const std::map<std::string, ActorWord> kWords{{"params", ActorWord::Params},
                                                         {"angleX", ActorWord::AngleX},
                                                         {"angleZ", ActorWord::AngleZ}};
    return kWords.at(name);
}

ActorSetting readSetting(const json& row) {
    return {row.at(0).get<std::string>(), row.at(1).get<std::string>(),
            readWord(row.at(2).get<std::string>()), row.at(3).get<unsigned>(),
            row.at(4).get<unsigned>()};
}

const ActorSetting* findRole(const json& roles, const std::string& source,
                             const std::vector<ActorSetting>& settings) {
    const auto found = roles.find(source);
    return found == roles.end() ? nullptr : &settings.at(found->get<std::size_t>());
}

std::optional<std::size_t> angleIndex(ActorWord word) {
    if (word == ActorWord::Params) {
        return std::nullopt;
    }
    return word == ActorWord::AngleX ? 0 : 2;
}

}  // namespace

unsigned ActorSetting::read(std::uint32_t params, const std::array<std::int16_t, 3>& angle) const {
    const auto index = angleIndex(word);
    const std::uint32_t whole = index ? static_cast<std::uint16_t>(angle.at(*index)) : params;
    return (whole >> shift) & unset();
}

void ActorSetting::write(std::uint32_t& params, std::array<std::int16_t, 3>& angle,
                         unsigned value) const {
    const auto placed = [&](std::uint32_t whole) {
        return (whole & ~(unset() << shift)) | ((value & unset()) << shift);
    };
    if (const auto index = angleIndex(word)) {
        std::int16_t& turned = angle.at(*index);
        turned = static_cast<std::int16_t>(placed(static_cast<std::uint16_t>(turned)));
    } else {
        params = placed(params);
    }
}

ActorSettings::ActorSettings() {
    const json file = json::parse(courage::embedded::kActorSettings);
    const json& roles = file.at("switches");
    for (const auto& [source, rows] : file.at("settings").items()) {
        Entry& entry = sources_[source];
        for (const json& row : rows) {
            entry.settings.push_back(readSetting(row));
        }
        entry.trigger = findRole(roles.at("triggers"), source, entry.settings);
        entry.wait = findRole(roles.at("waits"), source, entry.settings);
    }
    for (const auto& [actor, source] : file.at("actors").items()) {
        actors_[actor] = &sources_.at(source.get<std::string>());
    }
}

const ActorSettings& ActorSettings::known() {
    static const ActorSettings kSettings;
    return kSettings;
}

const ActorSettings::Entry& ActorSettings::entry(std::string_view actor) const {
    static const Entry kNone;
    const auto found = actors_.find(actor);
    return found == actors_.end() ? kNone : *found->second;
}

const std::vector<ActorSetting>& ActorSettings::of(std::string_view actor) const {
    return entry(actor).settings;
}

bool ActorSettings::uses(std::string_view actor, ActorWord word) const {
    return std::ranges::find(of(actor), word, &ActorSetting::word) != of(actor).end();
}

const ActorSetting* ActorSettings::trigger(std::string_view actor) const {
    return entry(actor).trigger;
}

const ActorSetting* ActorSettings::wait(std::string_view actor) const { return entry(actor).wait; }

}  // namespace stagekit
