#include <map>
#include <nlohmann/json.hpp>

#include "courage/embedded.hpp"
#include "courage/stage/talk.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr std::size_t kLinesInBox = 4;
constexpr char kTagStart = '\x1A';

struct Word {
    std::string code;
    std::size_t width = 0;
};

using Words = std::map<std::string, Word, std::less<>>;

std::string tag(std::string_view code) {
    std::string out{kTagStart, static_cast<char>(2 + code.size() / 2)};
    for (std::size_t at = 0; at < code.size(); at += 2) {
        out += static_cast<char>(std::stoi(std::string(code.substr(at, 2)), nullptr, 16));
    }
    return out;
}

const Words& words() {
    static const Words kWords = [] {
        const json table = json::parse(courage::embedded::kTalk);
        Words out;
        for (const json& in : table.at("words")) {
            out[in.at("name").get<std::string>()] = {tag(in.at("code").get<std::string>()),
                                                     in.value("width", std::size_t{0})};
        }
        return out;
    }();
    return kWords;
}

const std::map<char32_t, std::string_view>& plainLetters() {
    static const std::map<char32_t, std::string_view> kLetters{
        {0x2018, "'"}, {0x2019, "'"},  {0x201C, "\""}, {0x201D, "\""},
        {0x2013, "-"}, {0x2014, "--"}, {0x2026, "..."}};
    return kLetters;
}

char32_t nextLetter(std::string_view text, std::size_t& at) {
    const auto first = static_cast<unsigned char>(text[at++]);
    if (first < 0x80) {
        return first;
    }
    const int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : 1;
    char32_t letter = first & (0x3FU >> more);
    for (int left = more; left > 0 && at < text.size(); --left) {
        letter = letter << 6U | (static_cast<unsigned char>(text[at++]) & 0x3FU);
    }
    return letter;
}

class Page {
public:
    explicit Page(const TextBox& box) : lineWidth_(box.width), lines_(box.usedLines) {}

    void letter(char value) {
        word_ += value;
        ++width_;
    }

    void letter(char32_t value) {
        if (value <= 0xFF) {
            letter(static_cast<char>(value));
            return;
        }
        const auto plain = plainLetters().find(value);
        if (plain == plainLetters().end()) {
            fail("the game's letters have no U+{:04X}", static_cast<unsigned>(value));
        }
        for (const char each : plain->second) {
            letter(each);
        }
    }

    void code(const Word& word) {
        word_ += word.code;
        width_ += word.width;
    }

    void space() {
        endWord();
        gap_ = true;
    }

    void line() {
        endWord();
        if (used_ == 0) {
            const std::size_t rest = lines_ % kLinesInBox;
            addLines(rest == 0 ? 0 : kLinesInBox - rest);
            return;
        }
        addLines(1);
    }

    std::string take() {
        endWord();
        return std::move(out_);
    }

private:
    void addLines(std::size_t count) {
        out_.append(count, '\n');
        lines_ += count;
        used_ = 0;
        gap_ = false;
    }

    void endWord() {
        if (word_.empty()) {
            return;
        }
        if (used_ > 0 && used_ + width_ + 1 > lineWidth_) {
            addLines(1);
        }
        if (gap_ && used_ > 0) {
            out_ += ' ';
            ++used_;
        }
        out_ += word_;
        used_ += width_;
        word_.clear();
        width_ = 0;
        gap_ = false;
    }

    std::size_t lineWidth_;
    std::size_t lines_;
    std::string out_;
    std::string word_;
    std::size_t width_ = 0;
    std::size_t used_ = 0;
    bool gap_ = false;
};

}  // namespace

std::string talkText(std::string_view text, const TextBox& box) {
    Page page(box);
    for (std::size_t at = 0; at < text.size();) {
        if (text[at] == '{') {
            const std::size_t end = text.find('}', at);
            const auto word = words().find(text.substr(at + 1, end - at - 1));
            if (end == std::string_view::npos || word == words().end()) {
                fail("'{}' is not a special word", text.substr(at, 12));
            }
            page.code(word->second);
            at = end + 1;
            continue;
        }
        const char32_t letter = nextLetter(text, at);
        if (letter == '\n') {
            page.line();
        } else if (letter == ' ') {
            page.space();
        } else {
            page.letter(letter);
        }
    }
    return page.take();
}

}  // namespace stagekit
