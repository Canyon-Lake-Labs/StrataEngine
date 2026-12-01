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
int ObjRotateX(lua_State* L) { Check(L, 1)->transform.euler.x += (float)luaL_checknumber(L, 2); return 0; }
int ObjRotateY(lua_State* L) { Check(L, 1)->transform.euler.y += (float)luaL_checknumber(L, 2); return 0; }
int ObjRotateZ(lua_State* L) { Check(L, 1)->transform.euler.z += (float)luaL_checknumber(L, 2); return 0; }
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
int ObjAddImpulse(lua_State* L) {   // mass-aware: dv = impulse / mass
    if (auto* rb = Check(L, 1)->Get<Rigidbody>())
        if (!rb->isStatic) rb->velocity += ArgVec3(L, 2) / std::max(rb->mass, 0.0001f);
    return 0;
}
int ObjAddForce(lua_State* L) {   // continuous force, call every update: dv = F / m * dt
    if (auto* rb = Check(L, 1)->Get<Rigidbody>())
        if (!rb->isStatic) rb->velocity += ArgVec3(L, 2) * (Time::DeltaTime() / std::max(rb->mass, 0.0001f));
    return 0;
}
int ObjGetAngVel(lua_State* L) {
    auto* rb = Check(L, 1)->Get<Rigidbody>();
    return RetVec3(L, rb ? rb->angularVelocity : Vec3());
}
int ObjSetAngVel(lua_State* L) {   // degrees per second
    if (auto* rb = Check(L, 1)->Get<Rigidbody>()) rb->angularVelocity = ArgVec3(L, 2);
    return 0;
}
int ObjGetMass(lua_State* L) {
    auto* rb = Check(L, 1)->Get<Rigidbody>();
    lua_pushnumber(L, rb ? rb->mass : 0.0);
    return 1;
}
int ObjSetMass(lua_State* L) {
    if (auto* rb = Check(L, 1)->Get<Rigidbody>()) rb->mass = std::max((float)luaL_checknumber(L, 2), 0.0001f);
    return 0;
}
int ObjGetParent(lua_State* L) {
    GameObject* p = Check(L, 1)->transform.parent;
    if (p) PushObject(L, p); else lua_pushnil(L);
    return 1;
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
    {"getName", ObjName}, {"get_name", ObjName},
    {"getPosition", ObjGetPos}, {"get_position", ObjGetPos},
    {"setPosition", ObjSetPos}, {"set_position", ObjSetPos},
    {"getWorldPosition", ObjGetWorldPos}, {"get_world_position", ObjGetWorldPos},
    {"getRotation", ObjGetRot}, {"get_rotation", ObjGetRot},
    {"setRotation", ObjSetRot}, {"set_rotation", ObjSetRot},
    {"getScale", ObjGetScale}, {"get_scale", ObjGetScale},
    {"setScale", ObjSetScale}, {"set_scale", ObjSetScale},
    {"forward", ObjForward}, {"translate", ObjTranslate},
    {"rotateX", ObjRotateX}, {"rotate_x", ObjRotateX},
    {"rotateY", ObjRotateY}, {"rotate_y", ObjRotateY},
    {"rotateZ", ObjRotateZ}, {"rotate_z", ObjRotateZ},
    {"setActive", ObjSetActive}, {"set_active", ObjSetActive},
    {"isActive", ObjIsActive}, {"is_active", ObjIsActive},
    {"destroy", ObjDestroy},
    {"getVelocity", ObjGetVel}, {"get_velocity", ObjGetVel},
    {"setVelocity", ObjSetVel}, {"set_velocity", ObjSetVel},
    {"addVelocity", ObjAddVel}, {"add_velocity", ObjAddVel},
    {"addImpulse", ObjAddImpulse}, {"add_impulse", ObjAddImpulse},
    {"addForce", ObjAddForce}, {"add_force", ObjAddForce},
    {"getAngularVelocity", ObjGetAngVel}, {"get_angular_velocity", ObjGetAngVel},
    {"setAngularVelocity", ObjSetAngVel}, {"set_angular_velocity", ObjSetAngVel},
    {"getMass", ObjGetMass}, {"get_mass", ObjGetMass},
    {"setMass", ObjSetMass}, {"set_mass", ObjSetMass},
    {"getParent", ObjGetParent}, {"get_parent", ObjGetParent},
    {"playAudio", ObjPlay}, {"play_audio", ObjPlay},
    {"stopAudio", ObjStop}, {"stop_audio", ObjStop}, {nullptr, nullptr}};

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
        // Godot-style default actions map to keyboard keys for the GDScript subset.
        map["ui_left"] = Key::A; map["ui_right"] = Key::D;
        map["ui_up"] = Key::W; map["ui_down"] = Key::S;
        map["ui_accept"] = Key::Space; map["ui_cancel"] = Key::Escape;
        map["ui_select"] = Key::Space;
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
int InKeyReleased(lua_State* L) { lua_pushboolean(L, Input::IsKeyReleased(CheckKey(L, 1))); return 1; }
int InMousePressed(lua_State* L) { lua_pushboolean(L, Input::IsMousePressed((MouseButton)luaL_checkinteger(L, 1))); return 1; }
int InMouseReleased(lua_State* L) { lua_pushboolean(L, Input::IsMouseReleased((MouseButton)luaL_checkinteger(L, 1))); return 1; }
int InMousePos(lua_State* L) {
    Vec2 p = Input::MousePosition();
    lua_pushnumber(L, p.x); lua_pushnumber(L, p.y);
    return 2;
}
int InScroll(lua_State* L) { lua_pushnumber(L, Input::ScrollDelta().y); return 1; }
int InMouseDelta(lua_State* L) {
    Vec2 d = Input::MouseDelta();
    lua_pushnumber(L, d.x); lua_pushnumber(L, d.y);
    return 2;
}
int InAxis(lua_State* L) {   // Input.axis("a", "d") -> -1..1
    Key neg = CheckKey(L, 1), pos = CheckKey(L, 2);
    float v = 0.0f;
    if (Input::IsKeyDown(pos)) v += 1.0f;
    if (Input::IsKeyDown(neg)) v -= 1.0f;
    lua_pushnumber(L, v);
    return 1;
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
MenuComponent* FindMenu(lua_State* L) {
    Scene* sc = Sys(L)->CurrentScene();
    if (!sc) return nullptr;
    for (auto& o : sc->Objects())
        if (auto* m = o->Get<MenuComponent>()) return m;
    return nullptr;
}
int MenuSetDefault(lua_State* L) {
    if (auto* m = FindMenu(L)) m->useDefault = lua_toboolean(L, 1) != 0;
    return 0;
}
int MenuSetTitle(lua_State* L) {
    if (auto* m = FindMenu(L)) m->title = luaL_checkstring(L, 1);
    return 0;
}
int MenuSetSubtitle(lua_State* L) {
    if (auto* m = FindMenu(L)) m->subtitle = luaL_checkstring(L, 1);
    return 0;
}
int MenuClear(lua_State* L) {
    if (auto* m = FindMenu(L)) m->buttons.clear();
    return 0;
}
int MenuAddButton(lua_State* L) {   // Menu.addButton(label, action [, argument])
    if (auto* m = FindMenu(L)) {
        MenuButton b;
        b.label = luaL_checkstring(L, 1);
        b.action = luaL_optstring(L, 2, "resume");
        b.argument = luaL_optstring(L, 3, "");
        m->buttons.push_back(b);
    }
    return 0;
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
    RetVec3(L, hit.point);
    return 5;
}
int SceneLookRay(lua_State* L) {   // Scene.lookRay([maxDist]) -> object, distance, x,y,z | nil (primary camera)
    Scene* sc = Sys(L)->CurrentScene();
    PhysicsWorld* pw = Sys(L)->Physics();
    GameObject* cam = sc ? sc->FindPrimaryCamera() : nullptr;
    if (!cam || !pw) { lua_pushnil(L); return 1; }
    Ray r{cam->transform.WorldPosition(), SafeNormalize(cam->transform.Forward())};
    RaycastHit hit;
    if (!pw->Raycast(*sc, r, (float)luaL_optnumber(L, 1, 1000.0), hit)) { lua_pushnil(L); return 1; }
    PushObject(L, hit.object);
    lua_pushnumber(L, hit.distance);
    RetVec3(L, hit.point);
    return 5;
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
                              {"mouseDown", InMouseDown}, {"keyReleased", InKeyReleased},
                              {"mousePressed", InMousePressed}, {"mouseReleased", InMouseReleased},
                              {"mousePosition", InMousePos}, {"scroll", InScroll}, {"mouseDelta", InMouseDelta},
                              {"axis", InAxis}, {nullptr, nullptr}};
    SetFuncs(L, "Input", input);
    const luaL_Reg time[] = {{"delta", TimeDelta}, {"elapsed", TimeElapsed}, {nullptr, nullptr}};
    SetFuncs(L, "Time", time);
    const luaL_Reg scene[] = {{"find", SceneFind}, {"create", SceneCreate}, {"raycast", SceneRaycast}, {"lookRay", SceneLookRay}, {nullptr, nullptr}};
    SetFuncs(L, "Scene", scene);
    const luaL_Reg menu[] = {{"setDefault", MenuSetDefault}, {"setTitle", MenuSetTitle},
                             {"setSubtitle", MenuSetSubtitle}, {"clear", MenuClear},
                             {"addButton", MenuAddButton}, {nullptr, nullptr}};
    SetFuncs(L, "Menu", menu);
}

} // namespace strata
