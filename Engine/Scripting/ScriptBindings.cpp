// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Scripting/ScriptBindings.h"
#include "Audio/AudioSystem.h"
#include "Components/Component.h"
#include "Core/Time.h"
#include "Physics/Physics.h"
#include "Platform/Input.h"
#include "Scene/Scene.h"
#include "Scripting/ScriptSystem.h"
#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_map>

extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}

namespace strata {

namespace {
const char* kObjMeta = "strata.GameObject";
const char* kSysKey = "strata.system";

ScriptSystem* Sys(lua_State* L) {
    lua_getfield(L, LUA_REGISTRYINDEX, kSysKey);
    auto* s = static_cast<ScriptSystem*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return s;
}

// Handle userdata resolves through the live scene on every call, so a destroyed
// object produces a Lua error instead of a dangling pointer.
GameObject* Check(lua_State* L, int idx) {
    auto* id = static_cast<uint64_t*>(luaL_checkudata(L, idx, kObjMeta));
    Scene* sc = Sys(L)->CurrentScene();
    GameObject* o = sc ? sc->FindById(UUID(*id)) : nullptr;
    if (!o) luaL_error(L, "GameObject no longer exists");
    return o;
}

Vec3 ArgVec3(lua_State* L, int i) {
    return Vec3((float)luaL_checknumber(L, i), (float)luaL_checknumber(L, i + 1), (float)luaL_checknumber(L, i + 2));
}
int RetVec3(lua_State* L, const Vec3& v) {
    lua_pushnumber(L, v.x); lua_pushnumber(L, v.y); lua_pushnumber(L, v.z);
    return 3;
}

// --- GameObject methods
int ObjName(lua_State* L) { lua_pushstring(L, Check(L, 1)->name.c_str()); return 1; }
int ObjGetPos(lua_State* L) { return RetVec3(L, Check(L, 1)->transform.position); }
int ObjSetPos(lua_State* L) { Check(L, 1)->transform.position = ArgVec3(L, 2); return 0; }
int ObjGetWorldPos(lua_State* L) { return RetVec3(L, Check(L, 1)->transform.WorldPosition()); }
int ObjGetRot(lua_State* L) { return RetVec3(L, Check(L, 1)->transform.euler); }
int ObjSetRot(lua_State* L) { Check(L, 1)->transform.euler = ArgVec3(L, 2); return 0; }
int ObjGetScale(lua_State* L) { return RetVec3(L, Check(L, 1)->transform.scale); }
int ObjSetScale(lua_State* L) { Check(L, 1)->transform.scale = ArgVec3(L, 2); return 0; }
int ObjForward(lua_State* L) { return RetVec3(L, Check(L, 1)->transform.Forward()); }
int ObjTranslate(lua_State* L) { Check(L, 1)->transform.position += ArgVec3(L, 2); return 0; }
int ObjSetActive(lua_State* L) { Check(L, 1)->active = lua_toboolean(L, 2) != 0; return 0; }
int ObjIsActive(lua_State* L) { lua_pushboolean(L, Check(L, 1)->active); return 1; }
int ObjDestroy(lua_State* L) {
    GameObject* o = Check(L, 1);
    if (Scene* sc = Sys(L)->CurrentScene()) sc->QueueDestroy(o);
    return 0;
}
int ObjGetVel(lua_State* L) {
    auto* rb = Check(L, 1)->Get<Rigidbody>();
    return RetVec3(L, rb ? rb->velocity : Vec3());
}
int ObjSetVel(lua_State* L) {
    if (auto* rb = Check(L, 1)->Get<Rigidbody>()) rb->velocity = ArgVec3(L, 2);
    return 0;
}
int ObjAddVel(lua_State* L) {   // instantaneous velocity change
    if (auto* rb = Check(L, 1)->Get<Rigidbody>()) rb->velocity += ArgVec3(L, 2);
    return 0;
}
int ObjPlay(lua_State* L) {
    GameObject* o = Check(L, 1);
    auto* a = o->Get<AudioSource>();
    if (!a) return luaL_error(L, "object '%s' has no AudioSource", o->name.c_str());
    lua_pushboolean(L, AudioSystem::Get().Play(*a, o->transform.WorldPosition()));
    return 1;
}
int ObjStop(lua_State* L) {
    if (auto* a = Check(L, 1)->Get<AudioSource>()) AudioSystem::Get().Stop(*a);
    return 0;
}
int ObjEq(lua_State* L) {
    auto* a = static_cast<uint64_t*>(luaL_checkudata(L, 1, kObjMeta));
    auto* b = static_cast<uint64_t*>(luaL_testudata(L, 2, kObjMeta));
    lua_pushboolean(L, b && *a == *b);
    return 1;
}

const luaL_Reg kMethods[] = {
    {"getName", ObjName}, {"getPosition", ObjGetPos}, {"setPosition", ObjSetPos},
    {"getWorldPosition", ObjGetWorldPos}, {"getRotation", ObjGetRot}, {"setRotation", ObjSetRot},
    {"getScale", ObjGetScale}, {"setScale", ObjSetScale}, {"forward", ObjForward},
    {"translate", ObjTranslate}, {"setActive", ObjSetActive}, {"isActive", ObjIsActive},
    {"destroy", ObjDestroy}, {"getVelocity", ObjGetVel}, {"setVelocity", ObjSetVel},
    {"addVelocity", ObjAddVel}, {"playAudio", ObjPlay}, {"stopAudio", ObjStop}, {nullptr, nullptr}};

// --- log / print
int LogImpl(lua_State* L, bool err) {
    std::string msg;
    int n = lua_gettop(L);
    for (int i = 1; i <= n; ++i) {
        size_t len;
        const char* s = luaL_tolstring(L, i, &len);
        if (i > 1) msg += '\t';
        msg.append(s, len);
        lua_pop(L, 1);
    }
    Sys(L)->Report(msg, err);
    return 0;
}
int LuaPrint(lua_State* L) { return LogImpl(L, false); }
int LuaError(lua_State* L) { return LogImpl(L, true); }

// --- Input
Key KeyFromName(const std::string& name) {
    static std::unordered_map<std::string, Key> map;
    if (map.empty()) {
        for (int k = 0; k < (int)Key::Count; ++k) {
            std::string n = Input::KeyName((Key)k);
            if (n.rfind("Key", 0) == 0) continue;
            std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return std::tolower(c); });
            map.emplace(n, (Key)k);
        }
        map["escape"] = Key::Escape; map["shift"] = Key::LeftShift; map["ctrl"] = Key::LeftControl;
    }
    std::string n = name;
    std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return std::tolower(c); });
    auto it = map.find(n);
    return it == map.end() ? Key::Unknown : it->second;
}
Key CheckKey(lua_State* L, int i) {
    Key k = KeyFromName(luaL_checkstring(L, i));
    if (k == Key::Unknown) luaL_error(L, "unknown key name '%s'", lua_tostring(L, i));
    return k;
}
int InKeyDown(lua_State* L) { lua_pushboolean(L, Input::IsKeyDown(CheckKey(L, 1))); return 1; }
int InKeyPressed(lua_State* L) { lua_pushboolean(L, Input::IsKeyPressed(CheckKey(L, 1))); return 1; }
int InMouseDown(lua_State* L) { lua_pushboolean(L, Input::IsMouseDown((MouseButton)luaL_checkinteger(L, 1))); return 1; }
int InMouseDelta(lua_State* L) {
    Vec2 d = Input::MouseDelta();
    lua_pushnumber(L, d.x); lua_pushnumber(L, d.y);
    return 2;
}

// --- Time / Scene
int TimeDelta(lua_State* L) { lua_pushnumber(L, Time::DeltaTime()); return 1; }
int TimeElapsed(lua_State* L) { lua_pushnumber(L, Time::ElapsedTime()); return 1; }

int SceneFind(lua_State* L) {
    Scene* sc = Sys(L)->CurrentScene();
    GameObject* o = sc ? sc->Find(luaL_checkstring(L, 1)) : nullptr;
    if (o) PushObject(L, o); else lua_pushnil(L);
    return 1;
}
int SceneCreate(lua_State* L) {   // Scene.create(primitiveKind [, name])
    Scene* sc = Sys(L)->CurrentScene();
    if (!sc) return luaL_error(L, "no active scene");
    GameObject* o = sc->CreatePrimitive(luaL_checkstring(L, 1), luaL_optstring(L, 2, ""));
    PushObject(L, o);
    return 1;
}
int SceneRaycast(lua_State* L) {   // Scene.raycast(ox,oy,oz, dx,dy,dz [,maxDist]) -> object, distance | nil
    Scene* sc = Sys(L)->CurrentScene();
    PhysicsWorld* pw = Sys(L)->Physics();
    if (!sc || !pw) { lua_pushnil(L); return 1; }
    Ray r{ArgVec3(L, 1), SafeNormalize(ArgVec3(L, 4))};
    RaycastHit hit;
    if (!pw->Raycast(*sc, r, (float)luaL_optnumber(L, 7, 1000.0), hit)) { lua_pushnil(L); return 1; }
    PushObject(L, hit.object);
    lua_pushnumber(L, hit.distance);
    return 2;
}

void SetFuncs(lua_State* L, const char* table, const luaL_Reg* regs) {
    lua_newtable(L);
    luaL_setfuncs(L, regs, 0);
    lua_setglobal(L, table);
}
} // namespace

void PushObject(lua_State* L, GameObject* obj) {
    auto* id = static_cast<uint64_t*>(lua_newuserdatauv(L, sizeof(uint64_t), 0));
    *id = obj->id.Value();
    luaL_setmetatable(L, kObjMeta);
}

void RegisterScriptApi(lua_State* L, ScriptSystem* sys) {
    lua_pushlightuserdata(L, sys);
    lua_setfield(L, LUA_REGISTRYINDEX, kSysKey);

    if (luaL_newmetatable(L, kObjMeta)) {
        lua_newtable(L);
        luaL_setfuncs(L, kMethods, 0);
        lua_setfield(L, -2, "__index");
        lua_pushcfunction(L, ObjEq);
        lua_setfield(L, -2, "__eq");
        lua_pushcfunction(L, [](lua_State* S) -> int {
            auto* id = static_cast<uint64_t*>(luaL_checkudata(S, 1, kObjMeta));
            Scene* sc = Sys(S)->CurrentScene();
            GameObject* o = sc ? sc->FindById(UUID(*id)) : nullptr;
            lua_pushfstring(S, "GameObject(%s)", o ? o->name.c_str() : "destroyed");
            return 1;
        });
        lua_setfield(L, -2, "__tostring");
    }
    lua_pop(L, 1);

    lua_register(L, "print", LuaPrint);
    lua_register(L, "log", LuaPrint);
    lua_register(L, "logError", LuaError);

    const luaL_Reg input[] = {{"keyDown", InKeyDown}, {"keyPressed", InKeyPressed},
                              {"mouseDown", InMouseDown}, {"mouseDelta", InMouseDelta}, {nullptr, nullptr}};
    SetFuncs(L, "Input", input);
    const luaL_Reg time[] = {{"delta", TimeDelta}, {"elapsed", TimeElapsed}, {nullptr, nullptr}};
    SetFuncs(L, "Time", time);
    const luaL_Reg scene[] = {{"find", SceneFind}, {"create", SceneCreate}, {"raycast", SceneRaycast}, {nullptr, nullptr}};
    SetFuncs(L, "Scene", scene);
}

} // namespace strata
