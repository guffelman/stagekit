#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace stagekit {

inline constexpr std::string_view kOpening = "{([";
inline constexpr std::string_view kClosing = "})]";

inline bool isWordPart(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

inline bool isQuote(std::string_view token) {
    return token.starts_with('"') || token.starts_with('\'');
}

inline bool isQuoted(std::string_view token) {
    return isQuote(token) && token.size() > 1 && token.back() == token.front();
}

inline bool isWord(std::string_view token) {
    return !token.empty() && isWordPart(token.front()) &&
           std::isdigit(static_cast<unsigned char>(token.front())) == 0;
}

inline std::size_t longTextLength(std::string_view text) {
    if (!text.starts_with('[')) {
        return 0;
    }
    const std::size_t level = text.substr(1).find_first_not_of('=');
    if (level == std::string_view::npos || text[level + 1] != '[') {
        return 0;
    }
    const std::string closing = "]" + std::string(level, '=') + "]";
    const std::size_t end = text.find(closing, level + 2);
    return end == std::string_view::npos ? text.size() : end + closing.size();
}

inline std::size_t quotedLength(std::string_view text) {
    for (std::size_t at = 1; at < text.size(); ++at) {
        if (text[at] == '\\') {
            ++at;
        } else if (text[at] == text.front()) {
            return at + 1;
        }
    }
    return text.size();
}

struct Interpolation {
    std::size_t length = 0;
    std::vector<std::string_view> code;
};

inline Interpolation readInterpolation(std::string_view text) {
    Interpolation out;
    std::string open;
    std::size_t start = 0;
    std::size_t at = 0;
    const auto enter = [&] {
        open += text[at++];
        if (open.size() == 2) {
            start = at;
        }
    };
    const auto leave = [&] {
        if (open.size() == 2) {
            out.code.push_back(text.substr(start, at - start));
        }
        open.pop_back();
        ++at;
    };
    do {
        const std::string_view rest = text.substr(at);
        const char letter = rest.front();
        const bool inText = open.ends_with('`');
        if (letter == '{' || (letter == '`' && !inText)) {
            enter();
        } else if (letter == (inText ? '`' : '}')) {
            leave();
        } else if (inText) {
            at += letter == '\\' ? 2 : 1;
        } else if (rest.starts_with("--")) {
            const std::size_t length = longTextLength(rest.substr(2));
            at += length > 0 ? length + 2 : std::min(rest.find('\n'), rest.size());
        } else if (isQuote(rest)) {
            at += quotedLength(rest);
        } else {
            at += std::max<std::size_t>(1, longTextLength(rest));
        }
    } while (!open.empty() && at < text.size());
    out.length = std::min(at, text.size());
    return out;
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
            text_.remove_prefix(2);
            const std::size_t length = longTextLength(text_);
            text_.remove_prefix(length > 0 ? length : std::min(text_.find('\n'), text_.size()));
        }
    }

    [[nodiscard]] std::size_t length() const {
        if (text_.empty()) {
            return 0;
        }
        if (isQuote(text_)) {
            return quotedLength(text_);
        }
        if (text_.starts_with('`')) {
            return readInterpolation(text_).length;
        }
        if (const std::size_t length = longTextLength(text_); length > 0) {
            return length;
        }
        const bool number = std::isdigit(static_cast<unsigned char>(text_.front())) != 0;
        const auto end = std::ranges::find_if_not(
            text_, [&](char c) { return isWordPart(c) || (number && c == '.'); });
        return std::max<std::size_t>(1, static_cast<std::size_t>(end - text_.begin()));
    }

    std::string_view text_;
    std::string_view now_;
};

inline std::optional<double> readNumber(std::string_view token) {
    std::istringstream in{std::string(token)};
    in.imbue(std::locale::classic());
    double value = 0;
    return in >> value && in.peek() == EOF ? std::optional(value) : std::nullopt;
}

inline int depthChange(std::string_view token) {
    if (token.size() != 1) {
        return 0;
    }
    if (kOpening.find(token) != std::string_view::npos) {
        return 1;
    }
    return kClosing.find(token) != std::string_view::npos ? -1 : 0;
}

}  // namespace stagekit
