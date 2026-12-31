#include "courage/mod/mod_menu.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <ranges>
#include <set>

#include "mod/mod_actions.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

void checkChoice(const json& piece, const std::string& label) {
    const json& choices = piece.at("choices");
    if (std::ranges::find(choices, piece.at("value")) == choices.end()) {
        fail("{} starts with something that is not one of its choices", label);
    }
}

void checkNumber(const json& piece, const std::string& label) {
    const auto least = piece.at("least").get<double>();
    const auto most = piece.at("most").get<double>();
    const auto value = piece.at("value").get<double>();
    if (least >= most || piece.at("step").get<double>() <= 0) {
        fail("{} needs a smallest number below its largest, and a step above 0", label);
    }
    if (value < least || value > most) {
        fail("{} starts outside {} to {}", label, least, most);
    }
}

bool isSetting(const json& piece) { return piece.contains("key"); }

json fieldOf(const json& piece) {
    json out{{"key", piece.at("key")},
             {"label", piece.at("text")},
             {"description", piece.value("help", "")},
             {"default", piece.at("value")}};
    const std::string kind = piece.at("kind");
    if (kind == "switch") {
        out["kind"] = "bool";
    } else if (kind == "choice") {
        out["kind"] = "enum";
        out["options"] = json::array();
        for (const json& choice : piece.at("choices")) {
            out["options"].push_back({{"value", choice}, {"label", choice}});
        }
    } else {
        out.update({{"kind", "number"},
                    {"min", piece.at("least")},
                    {"max", piece.at("most")},
                    {"step", piece.at("step")}});
    }
    return out;
}

}  // namespace

void checkMenu(std::string_view menu) {
    std::set<std::string> keys;
    const json in = parseJson(menu);
    (void)in.at("title").get<std::string>();
    for (const json& piece : in.at("pieces")) {
        const std::string kind = piece.at("kind");
        const std::string label = piece.at("text");
        if (kind == "heading" || kind == "text" || kind == "missions") {
            continue;
        }
        if (kind == "button") {
            checkAction(piece, label);
            continue;
        }
        checkKey(piece, label, keys);
        if (kind == "switch") {
            (void)piece.at("value").get<bool>();
        } else if (kind == "choice") {
            checkChoice(piece, label);
        } else if (kind == "number") {
            checkNumber(piece, label);
        } else {
            fail("a menu has no piece called {}", kind);
        }
    }
}

std::string menuSettings(std::string_view menu) {
    const json in = parseJson(menu);
    json sections = json::array({{{"title", ""}, {"fields", json::array()}}});
    for (const json& piece : in.at("pieces")) {
        if (piece.at("kind") == "heading") {
            sections.push_back({{"title", piece.at("text")}, {"fields", json::array()}});
        } else if (isSetting(piece)) {
            sections.back()["fields"].push_back(fieldOf(piece));
        }
    }
    std::erase_if(sections.get_ref<json::array_t&>(),
                  [](const json& section) { return section.at("fields").empty(); });
    if (sections.empty()) {
        return {};
    }
    const json group{{"id", "menu"}, {"title", in.at("title")}, {"sections", sections}};
    return json{{"groups", {group}}}.dump(2) + "\n";
}

}  // namespace stagekit
