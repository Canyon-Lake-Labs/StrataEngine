// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Scripting/ScriptSystem.h"
#include "Assets/AssetManager.h"
#include "Components/Component.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Math.h"
#include "Scene/Scene.h"
#include "Scripting/GDScript.h"
#include "Scripting/ScriptBindings.h"
#include <algorithm>
#include <cctype>

extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}

namespace strata {

namespace {
std::string Lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

// GDScript uses `+` for string concatenation. The Lua backend uses `..`, but
// this metatable lets the translated subset keep the natural GDScript spelling.
int StringAdd(lua_State* L) {
    size_t a = 0, b = 0;
    const char* sa = luaL_checklstring(L, 1, &a);
    const char* sb = luaL_checklstring(L, 2, &b);
    std::string out(sa, a);
    out.append(sb, b);
    lua_pushlstring(L, out.data(), out.size());
    return 1;
}
} // namespace

ScriptSystem::ScriptSystem() { Reset(); }
ScriptSystem::~ScriptSystem() { if (L) lua_close(L); }

void ScriptSystem::Reset() {
    if (L) lua_close(L);
    L = luaL_newstate();
    luaL_openlibs(L);
    // Scripts get no process/file access beyond the Strata API.
    lua_pushnil(L); lua_setglobal(L, "os");
    lua_pushnil(L); lua_setglobal(L, "io");
    lua_pushnil(L); lua_setglobal(L, "dofile");
    lua_pushnil(L); lua_setglobal(L, "loadfile");
    lua_pushnil(L); lua_setglobal(L, "package");
    lua_pushnil(L); lua_setglobal(L, "require");
    // GDScript-style constants used by the translator.
    lua_getglobal(L, "math");
    lua_pushnumber(L, (lua_Number)TAU);
    lua_setfield(L, -2, "tau");
    lua_pop(L, 1);
    lua_getglobal(L, "tostring");
    lua_setglobal(L, "str");
    lua_getglobal(L, "tonumber");
    lua_setglobal(L, "float");
    lua_pushliteral(L, "");
    if (lua_getmetatable(L, -1)) {
        lua_pushcfunction(L, StringAdd);
        lua_setfield(L, -2, "__add");
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    RegisterScriptApi(L, this);
}

void ScriptSystem::Report(const std::string& msg, bool isError) {
    if (isError) { ++m_errors; STRATA_ERROR("[lua] {}", msg); }
    else STRATA_INFO("[lua] {}", msg);
    if (m_sink) m_sink(msg, isError);
}

bool ScriptSystem::RunString(const std::string& code, std::string* error) {
    if (luaL_dostring(L, code.c_str()) != LUA_OK) {
        std::string e = lua_tostring(L, -1) ? lua_tostring(L, -1) : "unknown error";
        lua_pop(L, 1);
        if (error) *error = e;
        return false;
    }
    return true;
}

bool ScriptSystem::LoadScript(GameObject& obj) {
    auto* sc = obj.Get<ScriptComponent>();
    if (!sc || sc->scriptPath.empty()) return false;
    sc->failed = false; sc->lastError.clear(); sc->runtimeEnvRef = -1;

    auto fail = [&](const std::string& msg) {
        sc->failed = true;
        sc->lastError = msg;
        Report(obj.name + ": " + msg, true);
        return false;
    };
    fs::Path path = AssetManager::Get().Resolve(sc->scriptPath);
    if (!fs::IsFile(path)) return fail("script not found: " + sc->scriptPath);
    std::string code = fs::ReadText(path);
    std::string ext = Lower(fs::Extension(path));
    if (ext == "gd" || ext == "gds") {
        std::string translateError;
        code = GDScriptToLua(code, &translateError);
        if (!translateError.empty()) return fail("GDScript: " + translateError);
        Report(obj.name + ": translated GDScript " + sc->scriptPath, false);
    }

    if (luaL_loadbuffer(L, code.data(), code.size(), ("@" + sc->scriptPath).c_str()) != LUA_OK) {
        std::string e = lua_tostring(L, -1); lua_pop(L, 1);
        return fail(e);
    }
    // Environment: fresh table falling back to globals.
    lua_newtable(L);
    lua_newtable(L);
    lua_pushglobaltable(L);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_pushvalue(L, -1);
    lua_setupvalue(L, -3, 1);          // chunk's _ENV
    PushObject(L, &obj);
    lua_setfield(L, -2, "self");
    lua_pushvalue(L, -1);
    sc->runtimeEnvRef = luaL_ref(L, LUA_REGISTRYINDEX);
    lua_pop(L, 1);                     // env; chunk remains on top
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        std::string e = lua_tostring(L, -1); lua_pop(L, 1);
        return fail(e);
    }
    return true;
}

void ScriptSystem::CallHook(GameObject& obj, const char* fn, int extraArgs, GameObject* other, float dt) {
    auto* sc = obj.Get<ScriptComponent>();
    if (!sc || sc->failed || sc->runtimeEnvRef < 0 || !sc->enabled) return;
    lua_rawgeti(L, LUA_REGISTRYINDEX, sc->runtimeEnvRef);
    lua_getfield(L, -1, fn);
    if (!lua_isfunction(L, -1)) { lua_pop(L, 2); return; }
    PushObject(L, &obj);
    if (extraArgs == 1) lua_pushnumber(L, dt);
    else if (extraArgs == 2 && other) PushObject(L, other);
    else extraArgs = 0;
    if (lua_pcall(L, 1 + (extraArgs ? 1 : 0), 0, 0) != LUA_OK) {
        std::string e = lua_tostring(L, -1) ? lua_tostring(L, -1) : "error";
        lua_pop(L, 1);
        sc->failed = true;
        sc->lastError = e;
        Report(obj.name + "." + fn + ": " + e, true);
    }
    lua_pop(L, 1);   // env
}

void ScriptSystem::Start(Scene& scene) {
    Reset();
    m_scene = &scene;
    m_errors = 0;
    // Snapshot the list: scripts may create objects during init.
    std::vector<GameObject*> objs;
    for (auto& o : scene.Objects()) if (o->ActiveInHierarchy() && o->Get<ScriptComponent>()) objs.push_back(o.get());
    for (auto* o : objs) if (LoadScript(*o)) CallHook(*o, "init", 0, nullptr, 0);
}

void ScriptSystem::Update(Scene& scene, float dt) {
    m_scene = &scene;
    std::vector<GameObject*> objs;
    for (auto& o : scene.Objects()) if (o->ActiveInHierarchy() && o->Get<ScriptComponent>()) objs.push_back(o.get());
    for (auto* o : objs) if (!o->pendingDestroy) CallHook(*o, "update", 1, nullptr, dt);
}

void ScriptSystem::OnCollision(GameObject* a, GameObject* b) {
    if (a && b) { CallHook(*a, "onCollision", 2, b, 0); CallHook(*b, "onCollision", 2, a, 0); }
}

void ScriptSystem::Stop(Scene* scene) {
    if (scene)
        for (auto& o : scene->Objects())
            if (auto* sc = o->Get<ScriptComponent>()) { sc->runtimeEnvRef = -1; sc->failed = false; }
    m_scene = nullptr;
    Reset();
}

} // namespace strata
