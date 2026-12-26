#include "stagekit/framework/script_info.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <iterator>
#include <locale>
#include <optional>
#include <sstream>

namespace stagekit {
namespace {

constexpr std::array<std::string_view, 14> kCalledByGame{
    "create",   "execute", "draw",   "enter",     "tick",     "leave", "linkNear",
    "linkGone", "used",    "talked", "talkEnded", "spokenTo", "hit",   "beaten"};
constexpr std::string_view kOpening = "{([";
constexpr std::string_view kClosing = "})]";

bool isWordPart(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }

bool isQuote(std::string_view token) { return token.starts_with('"') || token.starts_with('\''); }

bool isQuoted(std::string_view token) {
    return isQuote(token) && token.size() > 1 && token.back() == token.front();
}

bool isWord(std::string_view token) {
    return !token.empty() && isWordPart(token.front()) &&
           std::isdigit(static_cast<unsigned char>(token.front())) == 0;
}

class Tokens {
public:
    explicit Tokens(std::string_view text) : text_(text) { next(); }

    [[nodiscard]] std::string_view now() const { return now_; }

    std::string_view next() {
        skipBlank();
        now_ = text_.substr(0, length());
        text_.remove_prefix(now_.size());
        return now_;
    }

    bool take(std::string_view wanted) {
        if (now_ != wanted) {
            return false;
        }
        next();
        return true;
    }

private:
    void skipBlank() {
        for (;;) {
            text_.remove_prefix(std::min(text_.find_first_not_of(" \t\r\n"), text_.size()));
            if (!text_.starts_with("--")) {
                return;
            }
            const std::string_view end = text_.starts_with("--[[") ? "]]" : "\n";
            const std::size_t at = text_.find(end);
            text_.remove_prefix(at == std::string_view::npos ? text_.size() : at + end.size());
        }
    }

    [[nodiscard]] std::size_t length() const {
        if (text_.empty()) {
            return 0;
        }
        if (isQuote(text_)) {
            return quotedLength();
        }
        const bool number = std::isdigit(static_cast<unsigned char>(text_.front())) != 0;
        const auto end = std::ranges::find_if_not(
            text_, [&](char c) { return isWordPart(c) || (number && c == '.'); });
        return std::max<std::size_t>(1, static_cast<std::size_t>(end - text_.begin()));
    }

    [[nodiscard]] std::size_t quotedLength() const {
        for (std::size_t at = 1; at < text_.size(); ++at) {
            if (text_[at] == '\\') {
                ++at;
            } else if (text_[at] == text_.front()) {
                return at + 1;
            }
        }
        return text_.size();
    }

    std::string_view text_;
    std::string_view now_;
};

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

std::optional<double> readNumber(std::string_view token) {
    std::istringstream in{std::string(token)};
    in.imbue(std::locale::classic());
    double value = 0;
    return in >> value && in.peek() == EOF ? std::optional(value) : std::nullopt;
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

int depthChange(std::string_view token) {
    if (token.size() != 1) {
        return 0;
    }
    if (kOpening.find(token) != std::string_view::npos) {
        return 1;
    }
    return kClosing.find(token) != std::string_view::npos ? -1 : 0;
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
