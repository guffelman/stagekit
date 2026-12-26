#include <cstring>
#include <iterator>

#include <lua.h>
#include <lualib.h>

#include "exports.hpp"

namespace petrichor {
using ModuleFactory = int (*)(lua_State*);
void luau_register_module(const char* name, ModuleFactory factory);
}  // namespace petrichor

namespace {

struct Handle {
    int body;
    int joints;
};

int s_joints[body::kMaxBodies];

Handle checkBody(lua_State* L) {
    const int body = luaL_checkinteger(L, 1);
    if (body < 0 || body >= body::kMaxBodies || s_joints[body] == 0) {
        luaL_error(L, "no body %d", body);
    }
    return {body, s_joints[body]};
}

float number(lua_State* L, int index) { return static_cast<float>(luaL_checknumber(L, index)); }

int create(lua_State* L) {
    const int joints = luaL_checkinteger(L, 1);
    const int body = bodyCreate(joints);
    if (body >= 0) {
        s_joints[body] = joints;
    }
    lua_pushinteger(L, body);
    return 1;
}

int release(lua_State* L) {
    const int body = checkBody(L).body;
    s_joints[body] = 0;
    bodyRelease(body);
    return 0;
}

int joint(lua_State* L) {
    const auto [body, joints] = checkBody(L);
    const int index = luaL_checkinteger(L, 2);
    const int parent = luaL_checkinteger(L, 3);
    if (index < 0 || index >= joints || parent >= index) {
        luaL_error(L, "bad joint %d with parent %d", index, parent);
    }
    bodyParents(body)[index] = parent;
    bodyFlesh(body)[index] = {number(L, 4), number(L, 5), number(L, 6), number(L, 7),
                               number(L, 8), number(L, 9)};
    return 0;
}

int step(lua_State* L) {
    const auto [body, joints] = checkBody(L);
    void* bones = lua_tolightuserdata(L, 2);
    if (bones == nullptr) {
        luaL_error(L, "no bones");
    }
    const std::size_t size = static_cast<std::size_t>(joints) * sizeof(body::Matrix);
    std::memcpy(bodyInput(body), bones, size);
    bodyStep(body, number(L, 3));
    std::memcpy(bones, bodyOutput(body), size);
    return 0;
}

int ease(lua_State* L) {
    bodyEase(checkBody(L).body, number(L, 2));
    return 0;
}

int lean(lua_State* L) {
    bodyLean(checkBody(L).body, number(L, 2), number(L, 3), number(L, 4), number(L, 5), number(L, 6), number(L, 7));
    return 0;
}

int reel(lua_State* L) {
    bodyReel(checkBody(L).body);
    return 0;
}

int collapse(lua_State* L) {
    bodyCollapse(checkBody(L).body);
    return 0;
}

int rise(lua_State* L) {
    bodyRise(checkBody(L).body);
    return 0;
}

int ground(lua_State* L) {
    bodyGround(checkBody(L).body, number(L, 2), number(L, 3), number(L, 4), number(L, 5), number(L, 6), number(L, 7));
    return 0;
}

int hit(lua_State* L) {
    bodyHit(checkBody(L).body, number(L, 2), number(L, 3), number(L, 4), number(L, 5), number(L, 6), number(L, 7));
    return 0;
}

int carry(lua_State* L) {
    bodyCarry(checkBody(L).body, number(L, 2), number(L, 3), number(L, 4), number(L, 5), number(L, 6),
              number(L, 7), number(L, 8), number(L, 9));
    return 0;
}

int open(lua_State* L) {
    constexpr luaL_Reg kFunctions[] = {{"create", create}, {"release", release}, {"joint", joint},
                                       {"step", step},     {"hit", hit},         {"reel", reel},
                                       {"ease", ease},         {"lean", lean},
                                       {"collapse", collapse}, {"rise", rise}, {"ground", ground},
                                       {"carry", carry}};
    lua_createtable(L, 0, std::size(kFunctions));
    for (const luaL_Reg& function : kFunctions) {
        lua_pushcfunction(L, function.func, function.name);
        lua_setfield(L, -2, function.name);
    }
    return 1;
}

[[maybe_unused]] const bool kRegistered = [] {
    petrichor::luau_register_module("stagekit_movement.body", open);
    return true;
}();

}  // namespace
