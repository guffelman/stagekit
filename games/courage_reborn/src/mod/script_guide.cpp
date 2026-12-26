#include "courage/mod/script_guide.hpp"

#include <Luau/Ast.h>
#include <Luau/Autocomplete.h>
#include <Luau/BuiltinDefinitions.h>
#include <Luau/Error.h>
#include <Luau/Frontend.h>
#include <Luau/ToString.h>
#include <algorithm>
#include <format>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <ranges>
#include <regex>
#include <set>
#include <string_view>
#include <utility>

#include "courage/embedded.hpp"
#include "mod/script_libraries.hpp"
#include "stagekit/framework/script_info.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr const char* kScript = "script";
constexpr std::string_view kAnyMembers = "Augment.Hook";
constexpr std::string_view kGlobals = "globals";
constexpr std::string_view kAnyFunction = "(...any) -> ...any";
constexpr std::size_t kLongestDetail = 60;

std::string typeOf(const json& member) {
    if (member.is_array()) {
        std::string out = "{ ";
        for (const json& key : member) {
            out += std::format("{}: any, ", key.get<std::string>());
        }
        return out + "}";
    }
    const auto kind = member.get<std::string>();
    if (kind == "function") {
        return std::string(kAnyFunction);
    }
    return kind == "number" || kind == "string" ? kind : "any";
}

std::string moduleText(const std::string& name, const json& members) {
    if (name == kAnyMembers) {
        return "return {} :: any";
    }
    std::string out = "return ({} :: any) :: { ";
    for (const auto& [key, member] : members.items()) {
        out += std::format("{}: {}, ", key, typeOf(member));
    }
    return out + "}";
}

std::string withTypes(const std::string& script) {
    static const std::regex kCallback(
        R"((function\s+\w+:(?:create|execute|draw)\s*\(\s*\w+\s*,\s*\w+)\s*\))");
    return std::regex_replace(script, kCallback, "$1: fopAc_ac_c)");
}

class Modules final : public Luau::FileResolver {
public:
    Modules() {
        const json members = json::parse(courage::embedded::kScriptMembers);
        for (const auto& [name, own] : members.items()) {
            if (name != kGlobals) {
                texts_[name] = moduleText(name, own);
            }
        }
        for (const auto& [name, text] : scriptLibraries()) {
            texts_[std::string(name)] = text;
        }
    }

    void setShared(const ScriptTexts& shared) {
        for (const auto& [name, text] : shared) {
            texts_[name] = text;
        }
    }

    void setScript(const std::string& script) { texts_[kScript] = withTypes(script); }

    std::optional<Luau::SourceCode> readSource(const Luau::ModuleName& name) override {
        const auto found = texts_.find(name);
        return found == texts_.end()
                   ? std::nullopt
                   : std::optional(Luau::SourceCode{found->second, Luau::SourceCode::Module});
    }

    std::optional<Luau::ModuleInfo> resolveModule(const Luau::ModuleInfo*, Luau::AstExpr* path,
                                                  const Luau::TypeCheckLimits&) override {
        const auto* text = path->as<Luau::AstExprConstantString>();
        if (text == nullptr) {
            return std::nullopt;
        }
        return Luau::ModuleInfo{std::string(text->value.data, text->value.size)};
    }

private:
    std::map<std::string, std::string> texts_;
};

std::string definitions(const Luau::ScopePtr& builtIn) {
    std::string out(courage::embedded::kActorTypes);
    const json members = json::parse(courage::embedded::kScriptMembers);
    for (const auto& [name, kind] : members.at(kGlobals).items()) {
        if (!builtIn->linearSearchForBinding(name)) {
            out += std::format("declare {}: any\n", name);
        }
    }
    return out;
}

struct SelfUses final : Luau::AstVisitor {
    std::map<std::string, unsigned> calls;
    std::set<std::string> assigned;

    static const Luau::AstExprIndexName* onSelf(Luau::AstExpr* expression) {
        const auto* index = expression->as<Luau::AstExprIndexName>();
        const auto* owner = index ? index->expr->as<Luau::AstExprLocal>() : nullptr;
        return owner && std::string_view(owner->local->name.value) == "self" ? index : nullptr;
    }

    bool visit(Luau::AstExprCall* call) override {
        if (const auto* index = onSelf(call->func); index && call->self) {
            calls.try_emplace(index->index.value, index->indexLocation.begin.line);
        }
        return true;
    }

    bool visit(Luau::AstStatAssign* change) override {
        for (Luau::AstExpr* variable : change->vars) {
            if (const auto* index = onSelf(variable)) {
                assigned.insert(index->index.value);
            }
        }
        return true;
    }
};

struct Before {
    std::string owner;
    char separator = ' ';
};

Before wordsBefore(const std::string& script, ScriptSpot spot) {
    std::size_t start = 0;
    for (unsigned line = 0; line < spot.line && start != std::string::npos; ++line) {
        start = script.find('\n', start);
        start += start == std::string::npos ? 0 : 1;
    }
    if (start == std::string::npos) {
        return {};
    }
    static const std::regex kMember(R"((\w+)([.:])\w*$)");
    const std::string line = script.substr(start, spot.column);
    std::smatch match;
    return std::regex_search(line, match, kMember) ? Before{match[1], match.str(2)[0]} : Before{};
}

std::string textOf(const Luau::TypeError& error) {
    if (const auto* member = Luau::get<Luau::UnknownProperty>(error)) {
        return std::format("There is no '{}' here", member->key);
    }
    if (const auto* like = Luau::get<Luau::UnknownPropButFoundLikeProp>(error)) {
        return std::format("There is no '{}' here, did you mean '{}'?", like->key,
                           *like->candidates.begin());
    }
    if (const auto* symbol = Luau::get<Luau::UnknownSymbol>(error)) {
        return std::format("'{}' is not known here", symbol->name);
    }
    if (const auto* module = Luau::get<Luau::UnknownRequire>(error)) {
        return std::format("Scripts have no module '{}'", module->modulePath);
    }
    return Luau::toString(error);
}

std::string detailOf(const Luau::AutocompleteEntry& entry) {
    if (!entry.type) {
        return "";
    }
    const std::string out = Luau::toString(*entry.type, Luau::ToStringOptions{});
    const bool isTelling = out != "any" && out.find("...any") == std::string::npos;
    return isTelling && out.size() <= kLongestDetail ? out : "";
}

}  // namespace

bool isItemUse(const ScriptInfo& info) {
    return std::ranges::find(info.methods, "use") != info.methods.end();
}

std::set<std::string> knownMethods(const std::string& script, const ScriptInfo& info,
                                   const ScriptTexts& shared) {
    std::set<std::string> out(info.methods.begin(), info.methods.end());
    out.insert(info.tests.begin(), info.tests.end());
    const auto add = [&](std::string_view text) {
        const ScriptInfo library = readScriptInfo(text);
        out.insert(library.methods.begin(), library.methods.end());
    };
    std::string reached = script;
    for (const std::string& text : std::views::values(shared)) {
        add(text);
        reached += text;
    }
    for (const auto& [name, text] : scriptLibraries()) {
        if (reached.find(std::format("require(\"{}\")", name)) != std::string::npos) {
            add(text);
        }
    }
    if (isItemUse(info)) {
        add(courage::embedded::kItemUse);
    }
    return out;
}

class ScriptGuide::Checker {
public:
    Checker() : frontend_(Luau::SolverMode::Old, &modules_, &config_, options(false)) {
        config_.defaultConfig.mode = Luau::Mode::Nonstrict;
        load(frontend_.globals, false);
        load(frontend_.globalsForAutocomplete, true);
        for (const json& method : json::parse(courage::embedded::kScriptMethods)) {
            methods_.push_back(
                {method.at("name").get<std::string>(), method.at("args").get<std::string>()});
        }
    }

    std::vector<ScriptProblem> problems(const std::string& script, const ScriptTexts& shared) {
        modules_.setShared(shared);
        std::vector<ScriptProblem> out;
        for (const Luau::TypeError& error : check(script, false).errors) {
            if (error.moduleName == kScript) {
                out.push_back({error.location.begin.line + 1, textOf(error)});
            }
        }
        const SelfUses uses = selfUses();
        const std::set<std::string> known = knownMethods(script, readScriptInfo(script), shared);
        for (const auto& [name, line] : uses.calls) {
            const bool isBuiltIn =
                std::ranges::find(methods_, name, &ScriptHint::name) != methods_.end();
            if (!isBuiltIn && !known.contains(name) && !uses.assigned.contains(name)) {
                out.push_back({line + 1, std::format("There is no self:{}", name)});
            }
        }
        std::ranges::sort(out, {}, &ScriptProblem::line);
        return out;
    }

    std::vector<ScriptHint> hints(const std::string& script, ScriptSpot spot) {
        check(script, true);
        const Before before = wordsBefore(script, spot);
        if (before.owner == "self") {
            return selfHints(readScriptInfo(script), before.separator == ':');
        }
        const auto noStrings =
            [](const std::string&, std::optional<const Luau::ExternType*>,
               const std::optional<std::string>&) -> std::optional<Luau::AutocompleteEntryMap> {
            return std::nullopt;
        };
        const Luau::AutocompleteResult found =
            Luau::autocomplete(frontend_, kScript, {spot.line, spot.column}, noStrings);
        std::vector<ScriptHint> out;
        for (const auto& [name, entry] : found.entryMap) {
            if (!name.starts_with("__") && entry.kind != Luau::AutocompleteEntryKind::Type) {
                out.push_back({name, detailOf(entry)});
            }
        }
        std::ranges::sort(out, {}, &ScriptHint::name);
        return out;
    }

private:
    static Luau::FrontendOptions options(bool forHints) {
        Luau::FrontendOptions out;
        out.retainFullTypeGraphs = true;
        out.forAutocomplete = forHints;
        return out;
    }

    void load(Luau::GlobalTypes& globals, bool forHints) {
        Luau::registerBuiltinGlobals(frontend_, globals, forHints);
        const auto loaded = frontend_.loadDefinitionFile(globals, globals.globalScope,
                                                         definitions(globals.globalScope), "@game",
                                                         false, forHints);
        if (!loaded.success) {
            fail("the types of the game's scripts cannot be read");
        }
    }

    Luau::CheckResult check(const std::string& script, bool forHints) {
        modules_.setScript(script);
        frontend_.markDirty(kScript);
        return frontend_.check(kScript, options(forHints));
    }

    SelfUses selfUses() {
        SelfUses out;
        if (const Luau::SourceModule* source = frontend_.getSourceModule(kScript)) {
            source->root->visit(&out);
        }
        return out;
    }

    std::vector<ScriptHint> selfHints(const ScriptInfo& info, bool wantsMethods) {
        std::vector<ScriptHint> out;
        if (wantsMethods) {
            out = methods_;
            for (const std::string& method : info.methods) {
                out.push_back({method, "in this script"});
            }
            return out;
        }
        std::set<std::string> names = selfUses().assigned;
        names.insert(info.links.begin(), info.links.end());
        for (const ScriptProperty& property : info.properties) {
            names.insert(property.name);
        }
        for (const std::string& name : names) {
            out.push_back({name, ""});
        }
        return out;
    }

    Modules modules_;
    Luau::NullConfigResolver config_;
    Luau::Frontend frontend_;
    std::vector<ScriptHint> methods_;
};

ScriptGuide::ScriptGuide() : checker_(std::make_unique<Checker>()) {}

ScriptGuide::~ScriptGuide() = default;

std::vector<ScriptProblem> ScriptGuide::problems(const std::string& script,
                                                 const ScriptTexts& shared) {
    return checker_->problems(script, shared);
}

std::vector<ScriptHint> ScriptGuide::hints(const std::string& script, ScriptSpot spot) {
    return checker_->hints(script, spot);
}

}  // namespace stagekit
