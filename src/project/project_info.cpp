#include "stagekit/project/project_info.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr int kVersion = 1;
constexpr std::string_view kFallbackId = "MyMod";

bool isDigit(char letter) { return letter >= '0' && letter <= '9'; }

bool isPlain(char letter) {
    return isDigit(letter) || (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

std::string modIdFor(std::string_view name) {
    std::string out;
    bool starts = true;
    for (const char letter : name) {
        if (!isPlain(letter)) {
            starts = true;
        } else if (!out.empty() || !isDigit(letter)) {
            const bool raise = starts && letter >= 'a' && letter <= 'z';
            out += raise ? static_cast<char>(letter - 'a' + 'A') : letter;
            starts = false;
        }
    }
    return out.empty() ? std::string(kFallbackId) : out;
}

std::string readName(const json& in) {
    auto out = in.get<std::string>();
    if (out.empty() ||
        !std::ranges::all_of(out, [](char c) { return isPlain(c) || c == '_' || c == '-'; })) {
        fail("\"{}\" may only hold letters, digits, - and _", out);
    }
    return out;
}

ProjectInfo fromJson(const json& in) {
    ProjectInfo out;
    const json& mod = in.at("mod");
    out.mod.id = readName(mod.at("id"));
    out.mod.name = in.at("name").get<std::string>();
    out.mod.author = mod.at("author").get<std::string>();
    out.mod.version = mod.at("version").get<std::string>();
    std::ranges::transform(in.at("stages"), std::back_inserter(out.stages), readName);
    out.open = in.at("open").get<std::string>();
    out.game = in.value("game", std::string());
    return out;
}

}  // namespace

ProjectInfo newProjectInfo(const std::string& name) {
    ProjectInfo out;
    out.mod.id = modIdFor(name);
    out.mod.name = name;
    return out;
}

ProjectInfo readProjectInfo(const std::filesystem::path& file) {
    const std::string text = readText(file);
    try {
        const json in = parseJson(text);
        if (in.at("version").get<int>() > kVersion) {
            fail("{} was saved by a newer stageforge, update to open it", file.string());
        }
        return fromJson(in);
    } catch (const json::exception& error) {
        fail("{} is damaged and was left as it is: {}", file.string(), error.what());
    }
}

void writeProjectInfo(const std::filesystem::path& file, const ProjectInfo& info) {
    const json out{
        {"version", kVersion},
        {"name", info.mod.name},
        {"mod", {{"id", info.mod.id}, {"author", info.mod.author}, {"version", info.mod.version}}},
        {"stages", info.stages},
        {"open", info.open},
        {"game", info.game}};
    replaceText(file, out.dump(2) + "\n");
}

}  // namespace stagekit
