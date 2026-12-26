#include "mod/mod_actions.hpp"

#include <algorithm>
#include <cctype>

#include "courage/embedded.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

const json& actions() {
    static const json table = json::parse(courage::embedded::kModActionNames).at("actions");
    return table;
}

bool isName(const std::string& key) {
    return !key.empty() && std::isalpha(static_cast<unsigned char>(key.front())) != 0 &&
           std::ranges::all_of(key, [](unsigned char letter) {
               return std::isalnum(letter) != 0 || letter == '_';
           });
}

}  // namespace

void checkAction(const json& held, const std::string& label) {
    const json& name = held.at("action");
    const auto action =
        std::ranges::find(actions(), name, [](const json& one) { return one.at("name"); });
    if (action == actions().end()) {
        fail("{} does something unknown: {}", label, name.dump());
    }
    const std::string kind = action->at("value");
    const bool isText = kind == "text" || kind == "stage" || kind == "sound";
    if (isText != held.at("value").is_string()) {
        fail("{} needs {}", label, isText ? "a name" : "a number");
    }
}

void checkKey(const json& held, const std::string& label, std::set<std::string>& taken) {
    const std::string key = held.at("key");
    if (!isName(key)) {
        fail("{} needs a script name of letters, numbers and _, not '{}'", label, key);
    }
    if (!taken.insert(key).second) {
        fail("the script name {} is used twice", key);
    }
}

}  // namespace stagekit
