#include "stagekit/game/game_options.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <format>
#include <nlohmann/json.hpp>
#include <utility>

#include "stagekit/utility/error.hpp"
#include "utility/embedded.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr std::string_view kPreset = "qol.qol_preset";
constexpr std::string_view kCustomPreset = "3";
constexpr std::string_view kColors = "cosmetics";
constexpr std::array<std::string_view, 8> kLeftOut = {
    "game.creact_mode",
    "game.play_style_chosen",
    "game.hidden_menu_screenshots",
    "game.disabled_texture_packs",
    "game.texture_pack_order",
    "qol.intro_skip",
    "qol.display_skip",
    "qol.title_skip",
};

bool isLeftOut(std::string_view id) { return std::ranges::find(kLeftOut, id) != kLeftOut.end(); }

OptionValue readValue(const json& in) {
    if (in.is_boolean()) {
        return in.get<bool>();
    }
    if (in.is_number()) {
        return in.get<double>();
    }
    return in.get<std::string>();
}

std::pair<std::string, std::string> splitId(std::string_view id) {
    const std::size_t dot = id.find('.');
    if (dot == std::string_view::npos) {
        fail("{} is not a setting", id);
    }
    const std::string key(id.substr(dot + 1));
    return {std::string(id.substr(0, dot)), key == "mouse_mode" ? "mousemode" : key};
}

std::string titleOf(std::string_view id) {
    std::string out(id.substr(id.find('.') + 1));
    std::ranges::replace(out, '_', ' ');
    out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    return out;
}

bool isLiveOnly(std::string_view id) { return id == kPreset || id.starts_with(kSaveOption); }

Option readOption(const json& in, const std::string& heading) {
    Option out{.id = in.at("id").get<std::string>(),
               .label = in.at("label").get<std::string>(),
               .help = in.value("description", ""),
               .note = in.value("note", ""),
               .heading = heading,
               .unit = in.value("unit", "")};
    for (const json& choice : in.value("options", json::array())) {
        out.choices.push_back(
            {readValue(choice.at("value")), choice.at("label").get<std::string>()});
    }
    if (in.contains("min")) {
        out.range = {in.at("min").get<double>(), in.at("max").get<double>(),
                     in.at("step").get<double>()};
    }
    if (!out.choices.empty()) {
        out.value = out.choices.front().value;
    }
    out.needsGame = isLiveOnly(out.id);
    return out;
}

GameOptions readMenu(const json& menu) {
    GameOptions out;
    for (const json& category : menu) {
        OptionGroup& group = out.emplace_back(category.at("label").get<std::string>());
        std::string heading;
        for (const json& item : category.at("items")) {
            if (item.at("kind") == "header") {
                heading = item.at("label").get<std::string>();
            } else if (Option option = readOption(item, heading); !isLeftOut(option.id)) {
                group.options.push_back(std::move(option));
            }
        }
    }
    return out;
}

void addValues(GameOptions& options, const json& values) {
    OptionGroup colors{.title = "Colors"};
    OptionGroup others{.title = "Not in the game's menu"};
    for (const auto& [id, value] : values.items()) {
        if (Option* known = findOption(options, id)) {
            known->value = readValue(value);
        } else if (!isLeftOut(id)) {
            OptionGroup& group = id.starts_with(kColors) ? colors : others;
            group.options.push_back({.id = id, .label = titleOf(id), .value = readValue(value)});
        }
    }
    for (OptionGroup& group : {std::ref(colors), std::ref(others)}) {
        if (!group.options.empty()) {
            options.push_back(std::move(group));
        }
    }
}

OptionValue parse(const std::string& text, const OptionValue& like) {
    if (std::holds_alternative<std::string>(like)) {
        return text;
    }
    double number = 0;
    const auto [end, problem] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (problem != std::errc()) {
        return like;
    }
    return std::holds_alternative<bool>(like) ? OptionValue(number != 0) : OptionValue(number);
}

std::string print(const OptionValue& value) {
    if (const bool* on = std::get_if<bool>(&value)) {
        return *on ? "1" : "0";
    }
    if (const double* number = std::get_if<double>(&value)) {
        return std::format("{}", *number);
    }
    return std::get<std::string>(value);
}

const json& known() {
    static const json options = json::parse(embedded::kOptions);
    return options;
}

GameOptions listOptions(const json& menu, const json& values) {
    GameOptions out = readMenu(known().at("save"));
    std::ranges::move(readMenu(menu), std::back_inserter(out));
    addValues(out, values);
    return out;
}

}  // namespace

Option* findOption(GameOptions& options, std::string_view id) {
    for (OptionGroup& group : options) {
        const auto found = std::ranges::find(group.options, id, &Option::id);
        if (found != group.options.end()) {
            return &*found;
        }
    }
    return nullptr;
}

GameOptions knownOptions() { return listOptions(known().at("menu"), known().at("values")); }

GameOptions readOptions(std::string_view menu, std::string_view values) {
    return listOptions(json::parse(menu), json::parse(values));
}

void readConfig(GameOptions& options, const GameSettings& settings) {
    for (OptionGroup& group : options) {
        for (Option& option : group.options) {
            const auto [section, key] = splitId(option.id);
            const auto values = settings.find(section);
            if (values == settings.end()) {
                continue;
            }
            if (const auto text = values->second.find(key); text != values->second.end()) {
                option.value = parse(text->second, option.value);
            }
        }
    }
}

void writeConfig(GameSettings& settings, std::string_view id, const OptionValue& value) {
    if (isLiveOnly(id)) {
        fail("play the game to change this");
    }
    const auto [section, key] = splitId(id);
    settings[section][key] = print(value);
    if (section == "qol") {
        settings["qol"]["qol_preset"] = kCustomPreset;
    }
}

}  // namespace stagekit
