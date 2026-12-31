#include "stagekit/framework/tool_script.hpp"

#include <lua.h>
#include <luacode.h>
#include <lualib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <utility>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"
#include "utility/embedded.hpp"

namespace stagekit {
namespace {

using nlohmann::json;
using Clock = std::chrono::steady_clock;

constexpr auto kLongestRun = std::chrono::seconds(10);
constexpr int kDeepest = 32;
constexpr std::string_view kInspected = "inspected/script";
constexpr double kLargestWhole = 9007199254740992.0;

struct ToolText {
    std::string name;
    std::string text;
};

struct ToolRun {
    std::filesystem::path library;
    ReadModule read;
    Clock::time_point end = Clock::now() + kLongestRun;
};

ToolRun& runOf(lua_State* lua) { return *static_cast<ToolRun*>(lua_callbacks(lua)->userdata); }

void stopWhenLate(lua_State* lua, int) {
    if (Clock::now() > runOf(lua).end) {
        fail("it did not finish in {} seconds", kLongestRun.count());
    }
}

void pushValue(lua_State* lua, const json& value) {
    luaL_checkstack(lua, 4, "too many nested values");
    if (value.is_object()) {
        lua_newtable(lua);
        for (const auto& [key, member] : value.items()) {
            pushValue(lua, member);
            lua_setfield(lua, -2, key.c_str());
        }
    } else if (value.is_array()) {
        lua_newtable(lua);
        for (int index = 0; const json& member : value) {
            pushValue(lua, member);
            lua_rawseti(lua, -2, ++index);
        }
    } else if (value.is_string()) {
        const auto& text = value.get_ref<const std::string&>();
        lua_pushlstring(lua, text.data(), text.size());
    } else if (value.is_boolean()) {
        lua_pushboolean(lua, value.get<bool>() ? 1 : 0);
    } else if (value.is_number()) {
        lua_pushnumber(lua, value.get<double>());
    } else {
        lua_pushnil(lua);
    }
}

json readValue(lua_State* lua, int depth);

json readTable(lua_State* lua, int depth) {
    if (depth > kDeepest) {
        fail("its answer is nested too deeply");
    }
    luaL_checkstack(lua, 4, "too many nested values");
    json out = json::array();
    if (const int count = lua_objlen(lua, -1); count > 0) {
        for (int index = 1; index <= count; ++index) {
            lua_rawgeti(lua, -1, index);
            out.push_back(readValue(lua, depth));
            lua_pop(lua, 1);
        }
        return out;
    }
    lua_pushnil(lua);
    while (lua_next(lua, -2) != 0) {
        if (lua_type(lua, -2) != LUA_TSTRING) {
            fail("its answer has a list with gaps");
        }
        if (out.is_array()) {
            out = json::object();
        }
        out[lua_tostring(lua, -2)] = readValue(lua, depth);
        lua_pop(lua, 1);
    }
    return out;
}

json readValue(lua_State* lua, int depth) {
    switch (lua_type(lua, -1)) {
        case LUA_TNIL: return nullptr;
        case LUA_TBOOLEAN: return lua_toboolean(lua, -1) != 0;
        case LUA_TSTRING: return lua_tostring(lua, -1);
        case LUA_TTABLE: return readTable(lua, depth + 1);
        case LUA_TNUMBER: {
            const double number = lua_tonumber(lua, -1);
            if (!std::isfinite(number)) {
                fail("its answer has a number that is not finite");
            }
            if (number == std::floor(number) && std::abs(number) < kLargestWhole) {
                return static_cast<std::int64_t>(number);
            }
            return number;
        }
        default: fail("its answer may not hold a {}", luaL_typename(lua, -1));
    }
}

void load(lua_State* lua, const std::string& name, const std::string& source) {
    std::size_t size = 0;
    const std::unique_ptr<char, decltype(&std::free)> code(
        luau_compile(source.data(), source.size(), nullptr, &size), &std::free);
    if (luau_load(lua, ("=" + name).c_str(), code.get(), size, 0) != 0) {
        fail("{}", lua_tostring(lua, -1));
    }
}

std::string readLibrary(const ToolRun& run, const std::string& name) {
    if (name.find('/') == std::string::npos && !run.library.empty()) {
        return readText(safePath(run.library, name + ".luau"));
    }
    std::optional<std::string> found = run.read ? run.read(name) : std::nullopt;
    if (!found) {
        fail("the project has no library called {}", name);
    }
    return *std::move(found);
}

int require(lua_State* lua) {
    const std::string name = luaL_checkstring(lua, 1);
    luaL_findtable(lua, LUA_REGISTRYINDEX, "_MODULES", 1);
    if (lua_getfield(lua, -1, name.c_str()) != LUA_TNIL) {
        return 1;
    }
    lua_pop(lua, 1);
    load(lua, name, readLibrary(runOf(lua), name));
    lua_call(lua, 0, 1);
    lua_pushvalue(lua, -1);
    lua_setfield(lua, -3, name.c_str());
    return 1;
}

int runProtected(lua_State* lua) {
    const auto& arguments = *static_cast<const json*>(lua_touserdata(lua, 1));
    const auto& script = *static_cast<const ToolText*>(lua_touserdata(lua, 2));
    load(lua, script.name, script.text);
    lua_call(lua, 0, 1);
    if (!lua_istable(lua, -1) || lua_getfield(lua, -1, "run") != LUA_TFUNCTION) {
        fail("it has to return a table with a function called run");
    }
    for (const json& argument : arguments) {
        pushValue(lua, argument);
    }
    lua_call(lua, static_cast<int>(arguments.size()), 1);
    *static_cast<json*>(lua_touserdata(lua, 3)) = readValue(lua, 0);
    return 0;
}

std::string run(ToolRun run, ToolText script, const std::string& arguments) {
    const std::unique_ptr<lua_State, decltype(&lua_close)> state(luaL_newstate(), &lua_close);
    lua_State* lua = state.get();
    lua_callbacks(lua)->userdata = &run;
    lua_callbacks(lua)->interrupt = stopWhenLate;
    luaL_openlibs(lua);
    lua_pushcfunction(lua, require, "require");
    lua_setglobal(lua, "require");
    luaL_sandbox(lua);

    json given = parseJson(arguments);
    json answer;
    lua_pushcfunction(lua, runProtected, "run");
    lua_pushlightuserdata(lua, &given);
    lua_pushlightuserdata(lua, &script);
    lua_pushlightuserdata(lua, &answer);
    if (lua_pcall(lua, 3, 0, 0) != 0) {
        const char* reason = lua_tostring(lua, -1);
        fail("{} stopped: {}", script.name, reason != nullptr ? reason : "no reason");
    }
    return answer.dump();
}

}  // namespace

std::string runTool(const std::filesystem::path& script, const std::string& arguments,
                    ReadModule read) {
    return run({.library = script.parent_path() / "library", .read = std::move(read)},
               {script.stem().string(), readText(script)}, arguments);
}

std::string inspectScript(const std::string& script, const std::string& inspector,
                          const ReadModule& read) {
    const auto readOrStandIn = [&](const std::string& name) -> std::optional<std::string> {
        if (name == kInspected) {
            return script;
        }
        return read(name).value_or(std::string(embedded::kStandIn));
    };
    return run({.library = {}, .read = readOrStandIn}, {"the check", inspector}, "[]");
}

}  // namespace stagekit
