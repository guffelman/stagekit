#include "port/mod_options.hpp"

#include <nlohmann/json.hpp>
#include <utility>

#include "mod/other_mods.hpp"
#include "stagekit/framework/option_json.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr std::string_view kFile = "settings.json";

fs::path valuesFile(const fs::path& data, const fs::path& folder) {
    return safePath(data / "mod_data" / "storage", readMod(folder).id) / kFile;
}

json readObject(const fs::path& file) {
    if (!fs::is_regular_file(file)) {
        return json::object();
    }
    json in = parseJson(readText(file), DamagedJson::IsDiscarded);
    if (!in.is_object()) {
        fail("{} is not a settings file", file.string());
    }
    return in;
}

OptionValue defaultOf(const json& field, const std::vector<OptionChoice>& choices) {
    if (const auto given = field.find("default"); given != field.end()) {
        return readOptionValue(*given);
    }
    if (!choices.empty()) {
        return choices.front().value;
    }
    return field.contains("min") ? readOptionValue(field["min"]) : OptionValue(false);
}

Option readField(const json& field, const std::string& heading, const json& values) {
    const auto key = field.at("key").get<std::string>();
    Option out{.id = key,
               .label = field.value("label", optionTitle(key)),
               .help = field.value("description", ""),
               .heading = heading,
               .unit = field.value("unit", "")};
    for (const json& choice : field.value("options", json::array())) {
        const json& value = choice.at("value");
        out.choices.push_back(
            {readOptionValue(value),
             choice.value("label", value.is_string() ? value.get<std::string>() : value.dump())});
    }
    if (field.contains("min") && field.contains("max")) {
        out.range = {field["min"].get<double>(), field["max"].get<double>(),
                     field.value("step", 1.0)};
    }
    out.value = defaultOf(field, out.choices);
    if (const auto saved = values.find(key); saved != values.end()) {
        const OptionValue value = readOptionValue(*saved);
        if (value.index() == out.value.index()) {
            out.value = value;
        }
    }
    return out;
}

OptionGroup readGroup(const json& in, const json& values) {
    OptionGroup out{.title = in.value("title", optionTitle(in.value("id", "settings")))};
    const auto add = [&](const json& part, const std::string& heading) {
        for (const json& field : part.value("fields", json::array())) {
            out.options.push_back(readField(field, heading, values));
        }
    };
    for (const json& section : in.value("sections", json::array())) {
        add(section, section.value("title", ""));
    }
    add(in, "");
    return out;
}

}  // namespace

GameOptions readModOptions(const fs::path& data, const fs::path& folder) {
    const json schema = readObject(folder / "assets" / kFile);
    const json values = readObject(valuesFile(data, folder));
    GameOptions out;
    for (const json& group : schema.value("groups", json::array())) {
        out.push_back(readGroup(group, values));
    }
    return out;
}

void setModOption(const fs::path& data, const fs::path& folder, const std::string& id,
                  const OptionValue& value) {
    GameOptions options = readModOptions(data, folder);
    if (findOption(options, id) == nullptr) {
        fail("this mod has no setting called {}", id);
    }
    const fs::path file = valuesFile(data, folder);
    json values = readObject(file);
    std::visit([&](const auto& held) { values[id] = held; }, value);
    fs::create_directories(file.parent_path());
    replaceText(file, values.dump(2) + "\n");
}

void resetModOptions(const fs::path& data, const fs::path& folder) {
    fs::remove(valuesFile(data, folder));
}

}  // namespace stagekit::courage
