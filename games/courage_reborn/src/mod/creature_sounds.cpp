#include "courage/mod/creature_sounds.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>

#include "courage/embedded.hpp"
#include "stagekit/framework/script_tokens.hpp"
#include "stagekit/framework/tool_script.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

struct Entry {
    std::size_t start = 0;
    std::size_t end = 0;
    std::vector<std::string> options;
};

struct SoundTable {
    std::size_t opens = 0;
    std::optional<Entry> entry;
};

class SoundFinder {
public:
    explicit SoundFinder(std::string_view script) : script_(script), tokens_(script) {}

    std::optional<SoundTable> find(std::string_view table, std::string_view name) {
        while (!tokens_.now().empty()) {
            const bool isTable = tokens_.now() == table;
            tokens_.next();
            if (isTable && tokens_.take("=") && tokens_.now() == "{") {
                return readTable(name);
            }
        }
        return std::nullopt;
    }

private:
    [[nodiscard]] std::size_t place() const {
        return static_cast<std::size_t>(tokens_.now().data() - script_.data());
    }

    SoundTable readTable(std::string_view name) {
        SoundTable out{.opens = place() + 1, .entry = {}};
        tokens_.next();
        while (!tokens_.now().empty() && tokens_.now() != "}") {
            const std::size_t start = place();
            const bool isWanted = tokens_.now() == name;
            Entry entry = readEntry(start);
            if (isWanted) {
                out.entry = std::move(entry);
                return out;
            }
        }
        return out;
    }

    Entry readEntry(std::size_t start) {
        Entry out{.start = start, .end = 0, .options = {}};
        tokens_.next();
        tokens_.take("=");
        if (tokens_.now() == "{") {
            const Tokens before = tokens_;
            out.options = readOptions();
            tokens_ = before;
        }
        skipValue();
        out.end = tokens_.now() == "," ? place() + 1 : valueEnd_;
        tokens_.take(",");
        return out;
    }

    std::vector<std::string> readOptions() {
        std::vector<std::string> out;
        tokens_.next();
        while (!tokens_.now().empty() && tokens_.now() != "}") {
            const std::size_t start = place();
            const bool isNamed = isWord(tokens_.now());
            skipValue();
            if (isNamed) {
                out.emplace_back(script_.substr(start, place() - start));
            }
            tokens_.take(",");
        }
        return out;
    }

    void skipValue() {
        for (int depth = 0; !tokens_.now().empty(); tokens_.next()) {
            depth += depthChange(tokens_.now());
            if (depth < 0 || (depth == 0 && tokens_.now() == ",")) {
                return;
            }
            valueEnd_ = place() + tokens_.now().size();
        }
    }

    std::string_view script_;
    Tokens tokens_;
    std::size_t valueEnd_ = 0;
};

std::string_view tableOf(bool isVoice) { return isVoice ? "voice" : "sounds"; }

bool isNumber(const std::string& sound) {
    return !sound.empty() && std::ranges::all_of(sound, [](unsigned char letter) {
        return std::isdigit(letter) != 0;
    });
}

std::string written(const SoundMoment& moment, std::vector<std::string> parts) {
    for (const std::string& sound : moment.sounds) {
        parts.push_back(isNumber(sound) ? std::format("0x{:X}", std::stoul(sound))
                                        : json(sound).dump());
    }
    if (parts.size() == 1 && !moment.isVoice) {
        return std::format("{} = {},", moment.name, parts.front());
    }
    std::string list;
    for (const std::string& part : parts) {
        list += list.empty() ? part : ", " + part;
    }
    return std::format("{} = {{ {} }},", moment.name, list);
}

std::string without(std::string script, const Entry& entry) {
    const std::size_t line = script.find_last_not_of(" \t", entry.start - 1);
    const bool ownsLine = script[line] == '\n' && script[entry.end] == '\n';
    const std::size_t start = ownsLine ? line : entry.start;
    return script.erase(start, entry.end - start);
}

}  // namespace

std::vector<SoundMoment> readSounds(const std::string& script, const ReadModule& read) {
    const json in =
        json::parse(inspectScript(script, std::string(courage::embedded::kReadSounds), read));
    std::vector<SoundMoment> out;
    for (const json& moment : in.at("moments")) {
        out.push_back({moment.at("name"), moment.at("isVoice"), moment.at("sounds")});
    }
    return out;
}

bool hasSounds(std::string_view script, bool isVoice) {
    return SoundFinder(script).find(tableOf(isVoice), {}).has_value();
}

std::string setSounds(std::string_view script, const SoundMoment& moment) {
    const auto table = SoundFinder(script).find(tableOf(moment.isVoice), moment.name);
    if (!table) {
        fail("the script has no list called {}", tableOf(moment.isVoice));
    }
    std::string out(script);
    if (!table->entry) {
        const std::size_t next = script.find_first_not_of(" \t\n", table->opens);
        const std::string_view gap = script.substr(table->opens, next - table->opens);
        return moment.sounds.empty()
                   ? out
                   : out.insert(table->opens, std::format("{}{}", gap, written(moment, {})));
    }
    const Entry& entry = *table->entry;
    if (moment.sounds.empty()) {
        return without(std::move(out), entry);
    }
    return out.replace(entry.start, entry.end - entry.start, written(moment, entry.options));
}

}  // namespace stagekit
