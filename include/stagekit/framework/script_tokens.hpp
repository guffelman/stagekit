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
