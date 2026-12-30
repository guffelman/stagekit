#include "courage/mod/creature_moves.hpp"

#include <cmath>
#include <format>
#include <nlohmann/json.hpp>

#include "courage/embedded.hpp"
#include "stagekit/framework/script_tokens.hpp"
#include "stagekit/framework/tool_script.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr double kFinest = 1000;

struct Span {
    std::size_t start = 0;
    std::size_t length = 0;
};

struct FoundField {
    std::size_t opens = 0;
    std::optional<Span> number;
};

class MoveFinder {
public:
    explicit MoveFinder(std::string_view script) : script_(script), tokens_(script) {}

    std::optional<FoundField> find(const MoveField& field) {
        while (!tokens_.now().empty()) {
            if (enters(field.move) && (!field.swing || entersSwing(*field.swing))) {
                return readField(field.name);
            }
        }
        return std::nullopt;
    }

private:
    [[nodiscard]] std::size_t place() const {
        return static_cast<std::size_t>(tokens_.now().data() - script_.data());
    }

    bool enters(std::string_view name) {
        const bool isNamed = tokens_.now() == name;
        tokens_.next();
        return isNamed && tokens_.take("=") && tokens_.now() == "{";
    }

    bool findKey(std::string_view key) {
        Tokens ahead = tokens_;
        ahead.next();
        for (int depth = 1; depth > 0 && !ahead.now().empty();) {
            const bool isKey = depth == 1 && ahead.now() == key;
            depth += depthChange(ahead.now());
            ahead.next();
            if (isKey && ahead.take("=")) {
                tokens_ = ahead;
                return true;
            }
        }
        return false;
    }

    bool entersSwing(std::size_t swing) {
        if (!findKey("hits")) {
            return swing == 0;
        }
        tokens_.next();
        for (int depth = 1; depth > 0 && !tokens_.now().empty(); tokens_.next()) {
            if (depth == 1 && tokens_.now() == "{" && swing-- == 0) {
                return true;
            }
            depth += depthChange(tokens_.now());
        }
        return false;
    }

    FoundField readField(std::string_view name) {
        FoundField out{.opens = place() + 1, .number = {}};
        if (findKey(name)) {
            const std::size_t start = place();
            tokens_.take("-");
            if (!readNumber(tokens_.now())) {
                fail("{} is worked out by the script, so change it there", name);
            }
            out.number = Span{start, place() + tokens_.now().size() - start};
        }
        return out;
    }

    std::string_view script_;
    Tokens tokens_;
};

}  // namespace

CreatureMoves readMoves(const std::string& script, const ReadModule& read) {
    const json in =
        json::parse(inspectScript(script, std::string(courage::embedded::kReadMoves), read));
    CreatureMoves out{in.at("reach"), {}};
    for (const json& move : in.at("moves")) {
        CreatureMove& one = out.moves.emplace_back(move.at("name"), move.at("stands"));
        for (const auto& [name, value] : move.at("numbers").items()) {
            one.numbers[name] = value.get<float>();
        }
        for (const json& swing : move.at("swings")) {
            one.swings.push_back({swing.at("from"), swing.at("to"), swing.at("usesBlade")});
        }
    }
    return out;
}

std::optional<double> moveNumber(std::string_view script, const MoveField& field) {
    const auto found = MoveFinder(script).find(field);
    if (!found || !found->number) {
        return std::nullopt;
    }
    std::string_view number = script.substr(found->number->start, found->number->length);
    const bool isNegative = number.starts_with('-');
    number.remove_prefix(isNegative ? 1 : 0);
    const auto size = readNumber(number);
    return size && isNegative ? -*size : size;
}

std::string setMoveNumber(std::string_view script, const MoveField& field, double value) {
    const auto found = MoveFinder(script).find(field);
    if (!found) {
        fail("the script has no move called {}", field.move);
    }
    const std::string number = std::format("{}", std::round(value * kFinest) / kFinest);
    std::string out(script);
    if (found->number) {
        return out.replace(found->number->start, found->number->length, number);
    }
    return out.insert(found->opens, std::format(" {} = {},", field.name, number));
}

}  // namespace stagekit
