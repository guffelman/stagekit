#include "stagekit/framework/script_info.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <iterator>
#include <locale>
#include <optional>
#include <sstream>

#include "stagekit/framework/script_tokens.hpp"

namespace stagekit {
namespace {

constexpr std::array<std::string_view, 14> kCalledByGame{
    "create",   "execute", "draw",   "enter",     "tick",     "leave", "linkNear",
    "linkGone", "used",    "talked", "talkEnded", "spokenTo", "hit",   "beaten"};

std::string unquoted(std::string_view token) {
    std::string out;
    for (std::size_t at = 1; at + 1 < token.size(); ++at) {
        if (token[at] != '\\') {
            out += token[at];
            continue;
        }
        ++at;
        out += token[at] == 'n' ? '\n' : token[at];
    }
    return out;
}

std::optional<OptionValue> readValue(Tokens& tokens) {
    const bool negative = tokens.take("-");
    const std::string_view token = tokens.now();
    if (const auto number = readNumber(token)) {
        tokens.next();
        return negative ? -*number : *number;
    }
    if (negative) {
        return std::nullopt;
    }
    if (isQuoted(token)) {
        tokens.next();
        return unquoted(token);
    }
    if (token == "true" || token == "false") {
        tokens.next();
        return token == "true";
    }
    return std::nullopt;
}

bool endsField(std::string_view token) {
    return token.empty() || token == "," || token == ";" || token == "}";
}

void skipField(Tokens& tokens) {
    for (int depth = 0; !tokens.now().empty() && (depth > 0 || !endsField(tokens.now()));
         tokens.next()) {
        depth += depthChange(tokens.now());
    }
}

bool findTable(Tokens& tokens, std::string_view table) {
    while (!tokens.now().empty()) {
        if (tokens.take(".") && tokens.take(table) && tokens.take("=")) {
            return tokens.take("{");
        }
        tokens.next();
    }
    return false;
}

std::vector<ScriptProperty> readProperties(std::string_view script) {
    std::vector<ScriptProperty> out;
    Tokens tokens(script);
    if (!findTable(tokens, "properties")) {
        return out;
    }
    while (!tokens.now().empty() && tokens.now() != "}") {
        const std::string_view name = tokens.now();
        if (isWord(name) && tokens.next() == "=") {
            tokens.next();
            const auto value = readValue(tokens);
            if (value && endsField(tokens.now())) {
                out.push_back({std::string(name), *value});
            }
        }
        skipField(tokens);
        if (tokens.now() != "}") {
            tokens.next();
        }
    }
    return out;
}

std::vector<std::string> readNames(std::string_view script, std::string_view table) {
    std::vector<std::string> out;
    Tokens tokens(script);
    if (!findTable(tokens, table)) {
        return out;
    }
    for (; !tokens.now().empty() && tokens.now() != "}"; tokens.next()) {
        if (isQuoted(tokens.now())) {
            out.push_back(unquoted(tokens.now()));
        }
    }
    return out;
}

std::vector<std::string> readMethods(std::string_view script) {
    std::vector<std::string> out;
    for (Tokens tokens(script); !tokens.now().empty();) {
        if (tokens.now() != "function") {
            tokens.next();
            continue;
        }
        tokens.next();
        if (tokens.next() == ":" && isWord(tokens.next()) &&
            std::ranges::find(kCalledByGame, tokens.now()) == kCalledByGame.end()) {
            out.emplace_back(tokens.now());
        }
    }
    return out;
}

}  // namespace

ScriptInfo readScriptInfo(std::string_view script) {
    ScriptInfo out{.properties = readProperties(script),
                   .links = readNames(script, "links"),
                   .events = readNames(script, "events"),
                   .methods = readMethods(script)};
    const auto isTest = [](std::string_view name) { return name.starts_with("test"); };
    std::ranges::copy_if(out.methods, std::back_inserter(out.tests), isTest);
    std::erase_if(out.methods, isTest);
    return out;
}

}  // namespace stagekit
