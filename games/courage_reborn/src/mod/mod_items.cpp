#include "courage/mod/mod_items.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <vector>

#include "courage/embedded.hpp"
#include "courage/mod/item_looks.hpp"
#include "courage/stage/talk.hpp"
#include "mod/mod_actions.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr std::size_t kFoundWidth = 32;
constexpr std::size_t kGameSlots = 24;
constexpr std::string_view kAtOnce("\x1A\x05\x00\x00\x01", 5);
constexpr std::string_view kSlowly("\x1A\x05\x00\x00\x02", 5);

std::size_t slotOf(int number) {
    const auto at = std::ranges::find(ownItemNumbers(), number) - ownItemNumbers().begin();
    return kGameSlots + static_cast<std::size_t>(at);
}

std::string latinText(std::string_view letters) {
    std::string out;
    for (const char letter : letters) {
        const auto value = static_cast<unsigned char>(letter);
        if (value < 0x80) {
            out += letter;
        } else {
            out += static_cast<char>(0xC0 | value >> 6);
            out += static_cast<char>(0x80 | (value & 0x3F));
        }
    }
    return out;
}

std::string foundText(const json& item) {
    const std::string title = talkText(item.at("found").get<std::string>(), {kFoundWidth});
    const auto lines = static_cast<std::size_t>(std::ranges::count(title, '\n'));
    const std::string rest = talkText(item.at("text").get<std::string>(), {kFoundWidth, lines + 2});
    std::string out = std::string(kAtOnce) + title + std::string(kSlowly);
    if (!rest.empty()) {
        out += "\n\n" + rest;
    }
    return latinText(out);
}

}  // namespace

const std::vector<int>& ownItemNumbers() {
    static const auto numbers =
        json::parse(courage::embedded::kOwnItems).at("numbers").get<std::vector<int>>();
    return numbers;
}

void checkItems(std::string_view items) {
    static const json known = json::parse(courage::embedded::kItems);
    std::set<std::string> keys;
    std::set<int> taken;
    for (const json& item : parseJson(items)) {
        const std::string name = item.at("name");
        const int number = item.at("number");
        if (std::ranges::find(ownItemNumbers(), number) == ownItemNumbers().end()) {
            fail("{} cannot be item {}, the game uses it", name, number);
        }
        if (!taken.insert(number).second) {
            fail("two items have the number {}", number);
        }
        checkKey(item, name, keys);
        for (const char* look : {"model", "picture"}) {
            const json& wanted = item.at(look);
            if (!wanted.is_string() && !known.contains(std::to_string(wanted.get<int>()))) {
                fail("{} looks like an item the game does not have", name);
            }
        }
        if (item.at("picture") == "" && !item.at("model").is_string()) {
            fail("{} needs a picture, it has no model to draw one from", name);
        }
        if (item.at("action") != "") {
            checkAction(item, name);
        }
        if (const json& used = item.at("used"); used.at("action") != "") {
            checkAction(used, name);
        }
        (void)foundText(item);
        (void)talkText(name);
    }
}

std::string gameItems(std::string_view items) {
    json out = json::array();
    for (const json& item : parseJson(items)) {
        json made = item;
        made["text"] = latinText(talkText(item.at("text").get<std::string>(), {kFoundWidth}));
        made["slot"] = slotOf(item.at("number"));
        made["found"] = foundText(item);
        made["name"] = latinText(talkText(item.at("name").get<std::string>()));
        if (item.at("model").is_string()) {
            made["model"] = itemArchive(item.at("number"));
        }
        if (item.at("picture").is_string()) {
            made["picture"] = itemPicture(item.at("number"));
        }
        out.push_back(std::move(made));
    }
    return out.dump(1) + "\n";
}

const ItemUses& readyUses() {
    static const ItemUses uses{
        {"eat", std::string(courage::embedded::kUseEat)},
        {"give", std::string(courage::embedded::kUseGive)},
        {"hold", std::string(courage::embedded::kUseHold)},
        {"ride", std::string(courage::embedded::kUseRide)},
        {"swing", std::string(courage::embedded::kUseSwing)},
        {"throw", std::string(courage::embedded::kUseThrow)},
    };
    return uses;
}

ItemUses usesOf(std::string_view items, const ItemUses& own) {
    ItemUses out;
    for (const json& item : parseJson(items)) {
        const std::string use = item.at("use");
        if (use.empty()) {
            continue;
        }
        const ItemUses& from = own.contains(use) ? own : readyUses();
        const auto found = from.find(use);
        if (found == from.end()) {
            fail("{} has a use that is gone: {}", item.at("name").get<std::string>(), use);
        }
        out.insert(*found);
    }
    return out;
}

}  // namespace stagekit
