// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Scripting/ScriptBindings.h"
#include "Audio/AudioSystem.h"
#include "Components/Component.h"
#include "Core/Time.h"
#include "Physics/Physics.h"
#include "Physics/PhysicsTools.h"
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
int ObjEmit(lua_State* L) {
    GameObject* o = Check(L, 1);
    auto* e = o->Get<ParticleEmitter>();
    if (!e) return luaL_error(L, "object '%s' has no ParticleEmitter", o->name.c_str());
    int n = (int)luaL_optinteger(L, 2, 0);
    if (n > 0) e->Burst(n, o->transform.WorldPosition(), o->transform.WorldRotation());
    else e->Play();
    return 0;
}
int ObjStopEmit(lua_State* L) {
    if (auto* e = Check(L, 1)->Get<ParticleEmitter>()) e->Stop();
    return 0;
}
int ObjPlayAnim(lua_State* L) {
    GameObject* o = Check(L, 1);
    auto* a = o->Get<Animator>();
    if (!a) return luaL_error(L, "object '%s' has no Animator", o->name.c_str());
    if (lua_toboolean(L, 2)) a->Rewind();
    a->Play();
    return 0;
}
int ObjStopAnim(lua_State* L) {
    if (auto* a = Check(L, 1)->Get<Animator>()) a->Stop();
    return 0;
}
int ObjAnimPlaying(lua_State* L) {
    auto* a = Check(L, 1)->Get<Animator>();
    lua_pushboolean(L, a && a->playing);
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

// ---- audio control ----
AudioSource* AudioOf(lua_State* L) {
    GameObject* o = Check(L, 1);
    auto* a = o->Get<AudioSource>();
    if (!a) luaL_error(L, "object '%s' has no AudioSource", o->name.c_str());
    return a;
}
int ObjSetVolume(lua_State* L) { AudioOf(L)->volume = std::clamp((float)luaL_checknumber(L, 2), 0.0f, 4.0f); return 0; }
int ObjGetVolume(lua_State* L) { lua_pushnumber(L, AudioOf(L)->volume); return 1; }
int ObjSetPitch(lua_State* L) { AudioOf(L)->pitch = std::clamp((float)luaL_checknumber(L, 2), 0.05f, 4.0f); return 0; }
int ObjGetPitch(lua_State* L) { lua_pushnumber(L, AudioOf(L)->pitch); return 1; }
int AudioMaster(lua_State* L) { AudioSystem::Get().SetMasterVolume(std::clamp((float)luaL_checknumber(L, 1), 0.0f, 2.0f)); return 0; }

// ---- Timer ----
int TimerAfter(lua_State* L) {
    float t = (float)luaL_checknumber(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_settop(L, 2);
    lua_pushinteger(L, Sys(L)->AddTimer(t, false));   // AddTimer pops the function, so push the id after
    return 1;
}
int TimerEvery(lua_State* L) {
    float t = (float)luaL_checknumber(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_settop(L, 2);
    lua_pushinteger(L, Sys(L)->AddTimer(t, true));
    return 1;
}
int TimerCancel(lua_State* L) { Sys(L)->CancelTimer((int)luaL_checkinteger(L, 1)); return 0; }

// ---- Game ----
int GameLoadScene(lua_State* L) { Sys(L)->RequestScene(luaL_checkstring(L, 1)); return 0; }
int GameQuit(lua_State* L) { Sys(L)->RequestQuit(); return 0; }

// ---- Save (persistent variables) ----
int SaveSet(lua_State* L) {
    const char* key = luaL_checkstring(L, 1);
    Json& v = Sys(L)->Vars();
    switch (lua_type(L, 2)) {
        case LUA_TNIL: v.erase(key); break;
        case LUA_TBOOLEAN: v[key] = lua_toboolean(L, 2) != 0; break;
        case LUA_TNUMBER: v[key] = (double)lua_tonumber(L, 2); break;
        case LUA_TSTRING: v[key] = std::string(lua_tostring(L, 2)); break;
        default: return luaL_error(L, "Save.set: only numbers, strings and booleans can be saved");
    }
    return 0;
}
int SaveGet(lua_State* L) {
    const char* key = luaL_checkstring(L, 1);
    const Json& v = Sys(L)->Vars();
    auto it = v.find(key);
    if (it == v.end()) { lua_pushvalue(L, 2); return 1; }   // default (nil when omitted)
    if (it->is_boolean()) lua_pushboolean(L, it->get<bool>());
    else if (it->is_number()) lua_pushnumber(L, it->get<double>());
    else if (it->is_string()) lua_pushstring(L, it->get<std::string>().c_str());
    else lua_pushnil(L);
    return 1;
}
int SaveHas(lua_State* L) { lua_pushboolean(L, Sys(L)->Vars().contains(luaL_checkstring(L, 1))); return 1; }

// ---- Hud (immediate mode; queue is rebuilt every frame) ----
void HudColor(lua_State* L, int first, HudCmd& c) {
    for (int i = 0; i < 4; ++i)
        if (lua_isnumber(L, first + i)) c.color[i] = std::clamp((float)lua_tonumber(L, first + i), 0.0f, 1.0f);
}
int HudText(lua_State* L) {
    HudCmd c; c.kind = HudCmd::Kind::Text;
    c.x = (float)luaL_checknumber(L, 1); c.y = (float)luaL_checknumber(L, 2);
    c.text = luaL_checkstring(L, 3);
    if (lua_isnumber(L, 4)) c.size = std::clamp((float)lua_tonumber(L, 4), 6.0f, 200.0f);
    HudColor(L, 5, c);
    Sys(L)->PushHud(c);
    return 0;
}
int HudRect(lua_State* L) {
    HudCmd c; c.kind = HudCmd::Kind::Rect;
    c.x = (float)luaL_checknumber(L, 1); c.y = (float)luaL_checknumber(L, 2);
    c.w = (float)luaL_checknumber(L, 3); c.h = (float)luaL_checknumber(L, 4);
    HudColor(L, 5, c);
    Sys(L)->PushHud(c);
    return 0;
}
int HudBar(lua_State* L) {   // Hud.bar(x, y, w, h, fraction, r, g, b, a)
    HudCmd c; c.kind = HudCmd::Kind::Bar;
    c.x = (float)luaL_checknumber(L, 1); c.y = (float)luaL_checknumber(L, 2);
    c.w = (float)luaL_checknumber(L, 3); c.h = (float)luaL_checknumber(L, 4);
    c.frac = std::clamp((float)luaL_checknumber(L, 5), 0.0f, 1.0f);
    c.color[0] = 0.2f; c.color[1] = 0.8f; c.color[2] = 0.3f;
    HudColor(L, 6, c);
    Sys(L)->PushHud(c);
    return 0;
}
int HudWidth(lua_State* L) { lua_pushnumber(L, Sys(L)->HudWidth()); return 1; }
int HudHeight(lua_State* L) { lua_pushnumber(L, Sys(L)->HudHeight()); return 1; }

// ---- UI (.strataui game UI; see Engine/UI/UITools.h) ----
int UiLoad(lua_State* L) {   // UI.load(path) -> true, or false, error
    UIDocument d; std::string err;
    if (!UILoad(luaL_checkstring(L, 1), d, &err)) { lua_pushboolean(L, 0); lua_pushstring(L, err.c_str()); return 2; }
    Sys(L)->UI().SetDocument(d);
    lua_pushboolean(L, 1);
    return 1;
}
int UiSetText(lua_State* L) { lua_pushboolean(L, Sys(L)->UI().SetText(luaL_checkstring(L, 1), luaL_checkstring(L, 2))); return 1; }
int UiGetText(lua_State* L) {
    std::string s;
    if (!Sys(L)->UI().GetText(luaL_checkstring(L, 1), s)) { lua_pushnil(L); return 1; }
    lua_pushstring(L, s.c_str()); return 1;
}
int UiSetValue(lua_State* L) { lua_pushboolean(L, Sys(L)->UI().SetValue(luaL_checkstring(L, 1), (float)luaL_checknumber(L, 2))); return 1; }
int UiGetValue(lua_State* L) {
    float v = 0;
    if (!Sys(L)->UI().GetValue(luaL_checkstring(L, 1), v)) { lua_pushnil(L); return 1; }
    lua_pushnumber(L, v); return 1;
}
int UiSetChecked(lua_State* L) { lua_pushboolean(L, Sys(L)->UI().SetChecked(luaL_checkstring(L, 1), lua_toboolean(L, 2) != 0)); return 1; }
int UiIsChecked(lua_State* L) {
    bool c = false;
    if (!Sys(L)->UI().GetChecked(luaL_checkstring(L, 1), c)) { lua_pushnil(L); return 1; }
    lua_pushboolean(L, c); return 1;
}
int UiSetVisible(lua_State* L) { lua_pushboolean(L, Sys(L)->UI().SetVisible(luaL_checkstring(L, 1), lua_toboolean(L, 2) != 0)); return 1; }
int UiIsVisible(lua_State* L) { lua_pushboolean(L, Sys(L)->UI().IsVisible(luaL_checkstring(L, 1))); return 1; }
int UiSetItems(lua_State* L) {   // UI.setItems(id, {"a","b"})
    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<std::string> items;
    for (int i = 1;; ++i) {
        lua_rawgeti(L, 2, i);
        if (lua_isnil(L, -1)) { lua_pop(L, 1); break; }
        items.push_back(lua_tostring(L, -1) ? lua_tostring(L, -1) : "");
        lua_pop(L, 1);
    }
    lua_pushboolean(L, Sys(L)->UI().SetItems(luaL_checkstring(L, 1), items));
    return 1;
}
int UiSetSelected(lua_State* L) { lua_pushboolean(L, Sys(L)->UI().SetSelected(luaL_checkstring(L, 1), (int)luaL_checkinteger(L, 2) - 1)); return 1; }
int UiPlay(lua_State* L) { lua_pushboolean(L, Sys(L)->UI().Play(luaL_checkstring(L, 1))); return 1; }
int UiFire(lua_State* L) { lua_pushboolean(L, Sys(L)->UI().Fire(luaL_checkstring(L, 1), luaL_optstring(L, 2, "click"))); return 1; }
int UiPointerOver(lua_State* L) { lua_pushboolean(L, Sys(L)->UI().PointerOverUI()); return 1; }

// --- Nav (grid A*). The grid is rebuilt on demand; it lives in the ScriptSystem so it survives Lua resets.
int NavBuild(lua_State* L) {   // Nav.build(minX,minZ, maxX,maxZ [, cell, floorY, stepHeight, agentHeight])
    Scene* sc = Sys(L)->CurrentScene();
    float x0 = (float)luaL_checknumber(L, 1), z0 = (float)luaL_checknumber(L, 2);
    float x1 = (float)luaL_checknumber(L, 3), z1 = (float)luaL_checknumber(L, 4);
    float cell = std::max(0.05f, (float)luaL_optnumber(L, 5, 1.0));
    NavGrid& g = Sys(L)->Nav();
    g.Init(Vec3(std::min(x0, x1), 0, std::min(z0, z1)), cell, (int)std::ceil(std::fabs(x1 - x0) / cell),
           (int)std::ceil(std::fabs(z1 - z0) / cell));
    if (sc) g.BuildFromScene(*sc, (float)luaL_optnumber(L, 6, 0.0), (float)luaL_optnumber(L, 7, 0.3),
                             (float)luaL_optnumber(L, 8, 1.8));
    return 0;
}
int PushPath(lua_State* L, const std::vector<Vec3>& pts) {
    lua_createtable(L, (int)pts.size(), 0);
    for (size_t i = 0; i < pts.size(); ++i) {
        lua_createtable(L, 0, 3);
        lua_pushnumber(L, pts[i].x); lua_setfield(L, -2, "x");
        lua_pushnumber(L, pts[i].y); lua_setfield(L, -2, "y");
        lua_pushnumber(L, pts[i].z); lua_setfield(L, -2, "z");
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
    return 1;
}
int NavPath(lua_State* L) {   // Nav.path(fx,fy,fz, tx,ty,tz) -> { {x=,y=,z=}, ... } (empty when unreachable)
    return PushPath(L, Sys(L)->Nav().FindPath(ArgVec3(L, 1), ArgVec3(L, 4)));
}
int NavSmoothPath(lua_State* L) {   // Nav.smoothPath(fx,fy,fz, tx,ty,tz): same as path, with straight shortcuts
    NavGrid& g = Sys(L)->Nav();
    Vec3 from = ArgVec3(L, 1);
    return PushPath(L, g.SmoothPath(from, g.FindPath(from, ArgVec3(L, 4))));
}
int NavLineOfSight(lua_State* L) {   // Nav.hasLineOfSight(ax,az, bx,bz)
    NavGrid& g = Sys(L)->Nav();
    lua_pushboolean(L, g.HasLineOfSight(Vec3((float)luaL_checknumber(L, 1), 0, (float)luaL_checknumber(L, 2)),
                                        Vec3((float)luaL_checknumber(L, 3), 0, (float)luaL_checknumber(L, 4))));
    return 1;
}
int NavAddRegion(lua_State* L) {   // Nav.addRegion(name, minX,minZ, maxX,maxZ, cost [, blocked]) -> id
    Vec3 a((float)luaL_checknumber(L, 2), -1e4f, (float)luaL_checknumber(L, 3));
    Vec3 b((float)luaL_checknumber(L, 4), 1e4f, (float)luaL_checknumber(L, 5));
    lua_pushinteger(L, Sys(L)->Nav().AddRegion(luaL_checkstring(L, 1), a, b, (float)luaL_optnumber(L, 6, 1.0),
                                               lua_toboolean(L, 7) != 0));
    return 1;
}
int NavRemoveRegion(lua_State* L) {   // Nav.removeRegion(id) -> bool
    lua_pushboolean(L, Sys(L)->Nav().RemoveRegion((int)luaL_checkinteger(L, 1)));
    return 1;
}
int NavAddObstacle(lua_State* L) {   // Nav.addObstacle(minX,minZ, maxX,maxZ) -> id
    Vec3 a((float)luaL_checknumber(L, 1), -1e4f, (float)luaL_checknumber(L, 2));
    Vec3 b((float)luaL_checknumber(L, 3), 1e4f, (float)luaL_checknumber(L, 4));
    lua_pushinteger(L, Sys(L)->Nav().AddObstacle(a, b));
    return 1;
}
int NavRemoveObstacle(lua_State* L) {   // Nav.removeObstacle(id) -> bool
    lua_pushboolean(L, Sys(L)->Nav().RemoveObstacle((int)luaL_checkinteger(L, 1)));
    return 1;
}
int NavBlocked(lua_State* L) {   // Nav.isBlocked(x, z)
    NavGrid& g = Sys(L)->Nav();
    int cx, cz;
    g.WorldToCell(Vec3((float)luaL_checknumber(L, 1), 0, (float)luaL_checknumber(L, 2)), cx, cz);
    lua_pushboolean(L, g.Valid() && g.Blocked(cx, cz));
    return 1;
}
int NavSetBlocked(lua_State* L) {   // Nav.setBlocked(x, z, blocked)
    NavGrid& g = Sys(L)->Nav();
    int cx, cz;
    g.WorldToCell(Vec3((float)luaL_checknumber(L, 1), 0, (float)luaL_checknumber(L, 2)), cx, cz);
    g.SetBlocked(cx, cz, lua_toboolean(L, 3) != 0);
    return 0;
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
    {"setVolume", ObjSetVolume}, {"set_volume", ObjSetVolume}, {"getVolume", ObjGetVolume}, {"get_volume", ObjGetVolume},
    {"setPitch", ObjSetPitch}, {"set_pitch", ObjSetPitch}, {"getPitch", ObjGetPitch}, {"get_pitch", ObjGetPitch},
    {"playAudio", ObjPlay}, {"play_audio", ObjPlay},
    {"stopAudio", ObjStop}, {"stop_audio", ObjStop},
    {"emit", ObjEmit}, {"stopEmit", ObjStopEmit}, {"stop_emit", ObjStopEmit},
    {"playAnimation", ObjPlayAnim}, {"play_animation", ObjPlayAnim},
    {"stopAnimation", ObjStopAnim}, {"stop_animation", ObjStopAnim},
    {"isAnimating", ObjAnimPlaying}, {"is_animating", ObjAnimPlaying}, {nullptr, nullptr}};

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

int PushShapeHit(lua_State* L, const ShapeHit& h) {
    PushObject(L, h.object);
    lua_pushnumber(L, h.distance);
    RetVec3(L, h.point);
    RetVec3(L, h.normal);
    return 8;
}
int SceneSphereCast(lua_State* L) {   // Scene.sphereCast(ox,oy,oz, dx,dy,dz, radius [,maxDist [,layerMask]]) -> object, distance, x,y,z, nx,ny,nz | nil
    Scene* sc = Sys(L)->CurrentScene();
    if (!sc) { lua_pushnil(L); return 1; }
    ShapeHit h;
    uint32_t mask = (uint32_t)luaL_optinteger(L, 9, (lua_Integer)kAllLayers);
    if (!PhysicsQuery::SphereCast(*sc, ArgVec3(L, 1), ArgVec3(L, 4), (float)luaL_checknumber(L, 7),
                                  (float)luaL_optnumber(L, 8, 1000.0), mask, h)) { lua_pushnil(L); return 1; }
    return PushShapeHit(L, h);
}
int SceneOverlapSphere(lua_State* L) {   // Scene.overlapSphere(x,y,z, radius [,layerMask]) -> table of objects
    lua_newtable(L);
    Scene* sc = Sys(L)->CurrentScene();
    if (!sc) return 1;
    uint32_t mask = (uint32_t)luaL_optinteger(L, 5, (lua_Integer)kAllLayers);
    int i = 1;
    for (GameObject* o : PhysicsQuery::OverlapSphere(*sc, ArgVec3(L, 1), (float)luaL_checknumber(L, 4), mask)) {
        PushObject(L, o);
        lua_rawseti(L, -2, i++);
    }
    return 1;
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
    const luaL_Reg scene[] = {{"find", SceneFind}, {"create", SceneCreate}, {"raycast", SceneRaycast}, {"lookRay", SceneLookRay}, {"sphereCast", SceneSphereCast}, {"overlapSphere", SceneOverlapSphere}, {nullptr, nullptr}};
    SetFuncs(L, "Scene", scene);
    const luaL_Reg nav[] = {{"build", NavBuild}, {"path", NavPath}, {"isBlocked", NavBlocked}, {"setBlocked", NavSetBlocked},
        {"smoothPath", NavSmoothPath}, {"hasLineOfSight", NavLineOfSight}, {"addRegion", NavAddRegion},
        {"removeRegion", NavRemoveRegion}, {"addObstacle", NavAddObstacle}, {"removeObstacle", NavRemoveObstacle}, {nullptr, nullptr}};
    SetFuncs(L, "Nav", nav);
    const luaL_Reg menu[] = {{"setDefault", MenuSetDefault}, {"setTitle", MenuSetTitle},
                             {"setSubtitle", MenuSetSubtitle}, {"clear", MenuClear},
                             {"addButton", MenuAddButton}, {nullptr, nullptr}};
    SetFuncs(L, "Menu", menu);
    const luaL_Reg timer[] = {{"after", TimerAfter}, {"every", TimerEvery}, {"cancel", TimerCancel}, {nullptr, nullptr}};
    SetFuncs(L, "Timer", timer);
    const luaL_Reg game[] = {{"loadScene", GameLoadScene}, {"quit", GameQuit}, {nullptr, nullptr}};
    SetFuncs(L, "Game", game);
    const luaL_Reg save[] = {{"set", SaveSet}, {"get", SaveGet}, {"has", SaveHas}, {nullptr, nullptr}};
    SetFuncs(L, "Save", save);
    const luaL_Reg hud[] = {{"text", HudText}, {"rect", HudRect}, {"bar", HudBar},
                            {"width", HudWidth}, {"height", HudHeight}, {nullptr, nullptr}};
    SetFuncs(L, "Hud", hud);
    const luaL_Reg ui[] = {{"load", UiLoad}, {"setText", UiSetText}, {"getText", UiGetText}, {"setValue", UiSetValue},
                           {"getValue", UiGetValue}, {"setChecked", UiSetChecked}, {"isChecked", UiIsChecked},
                           {"setVisible", UiSetVisible}, {"isVisible", UiIsVisible}, {"setItems", UiSetItems},
                           {"setSelected", UiSetSelected}, {"play", UiPlay}, {"fire", UiFire},
                           {"pointerOver", UiPointerOver}, {nullptr, nullptr}};
    SetFuncs(L, "UI", ui);
    const luaL_Reg audio[] = {{"setMasterVolume", AudioMaster}, {nullptr, nullptr}};
    SetFuncs(L, "Audio", audio);

    // Events: a script-to-script publish/subscribe bus. Lives in the Lua state, so it is
    // cleared whenever the scripting state is reset (play start/stop).
    static const char* kEventsPrelude = R"LUA(
Events = {}
local handlers, nextId = {}, 0
function Events.on(name, fn)
    nextId = nextId + 1
    handlers[name] = handlers[name] or {}
    handlers[name][nextId] = fn
    return nextId
end
function Events.off(id)
    for _, list in pairs(handlers) do list[id] = nil end
end
function Events.emit(name, ...)
    local list = handlers[name]
    if not list then return 0 end
    local ids = {}
    for id in pairs(list) do ids[#ids + 1] = id end
    table.sort(ids)
    local n = 0
    for _, id in ipairs(ids) do
        local fn = list[id]
        if fn then
            local ok, err = pcall(fn, ...)
            if not ok then logError("Events." .. name .. ": " .. tostring(err)) end
            n = n + 1
        end
    end
    return n
end
)LUA";
    if (luaL_dostring(L, kEventsPrelude) != LUA_OK) lua_pop(L, 1);
}

} // namespace strata
