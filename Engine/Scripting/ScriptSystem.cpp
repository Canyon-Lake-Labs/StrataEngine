// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Scripting/ScriptSystem.h"
#include "Core/DebugTools.h"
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
    m_timers.clear();   // refs die with the old state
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
    InstallHook();
}

namespace {
void BreakLineHook(lua_State* L, lua_Debug* ar) {
    auto* self = *(ScriptSystem**)lua_getextraspace(L);
    if (self) self->OnLine(ar);
}

std::string DescribeValue(lua_State* L, int idx) {
    idx = lua_absindex(L, idx);
    switch (lua_type(L, idx)) {
        case LUA_TNIL: return "nil";
        case LUA_TBOOLEAN: return lua_toboolean(L, idx) ? "true" : "false";
        case LUA_TNUMBER: case LUA_TSTRING: { lua_pushvalue(L, idx); std::string r = lua_tostring(L, -1); lua_pop(L, 1); return r; }
        default: return std::string("<") + luaL_typename(L, idx) + ">";
    }
}
} // namespace

void ScriptSystem::SetBreakpoints(const std::vector<std::pair<std::string, int>>& bps) {
    m_breaks = bps;
    InstallHook();
}

void ScriptSystem::InstallHook() {
    if (!L) return;
    *(ScriptSystem**)lua_getextraspace(L) = this;
    if (m_breaks.empty()) lua_sethook(L, nullptr, 0, 0);
    else lua_sethook(L, BreakLineHook, LUA_MASKLINE, 0);
}

bool ScriptSystem::TakeBreakHit(BreakHit& out) {
    if (!m_hasHit) return false;
    out = std::move(m_hit); m_hasHit = false;
    return true;
}

void ScriptSystem::OnLine(lua_Debug* ar) {
    if (m_hasHit) return;   // one hit per frame is enough; the host pauses afterwards
    lua_getinfo(L, "Sl", ar);
    if (!ar->source || ar->source[0] != '@') return;
    const char* chunk = ar->source + 1;
    bool hit = false;
    for (const auto& b : m_breaks) if (b.second == ar->currentline && b.first == chunk) { hit = true; break; }
    if (!hit) return;

    m_hit = BreakHit{}; m_hit.script = chunk; m_hit.line = ar->currentline;
    for (int lv = 0; lv < 32; ++lv) {
        lua_Debug fr;
        if (!lua_getstack(L, lv, &fr)) break;
        lua_getinfo(L, "nSl", &fr);
        BreakHit::Frame f;
        f.func = fr.name ? fr.name : (fr.what && fr.what[0] == 'm' ? "<main>" : "?");
        f.script = fr.source && fr.source[0] == '@' ? fr.source + 1 : fr.short_src;
        f.line = fr.currentline;
        m_hit.stack.push_back(f);
    }
    // Locals of the paused function; they also form the scope for watch expressions.
    lua_newtable(L);                       // scope
    for (int i = 1;; ++i) {
        const char* name = lua_getlocal(L, ar, i);
        if (!name) break;
        if (name[0] != '(') {
            m_hit.locals.push_back({name, DescribeValue(L, -1)});
            lua_pushvalue(L, -1); lua_setfield(L, -3, name);
        }
        lua_pop(L, 1);
    }
    lua_newtable(L);                       // metatable: fall back to globals
    lua_pushglobaltable(L); lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    for (const auto& w : m_watches) {
        std::string code = "return " + w;
        std::string val;
        if (luaL_loadstring(L, code.c_str()) != LUA_OK) { val = "<syntax error>"; lua_pop(L, 1); }
        else {
            lua_pushvalue(L, -2); lua_setupvalue(L, -2, 1);
            lua_sethook(L, nullptr, 0, 0);     // never break inside a watch
            if (lua_pcall(L, 0, 1, 0) != LUA_OK) { val = std::string("<error: ") + (lua_tostring(L, -1) ? lua_tostring(L, -1) : "?") + ">"; lua_pop(L, 1); }
            else { val = DescribeValue(L, -1); lua_pop(L, 1); }
            lua_sethook(L, BreakLineHook, LUA_MASKLINE, 0);
        }
        m_hit.watches.push_back({w, val});
    }
    lua_pop(L, 1);                         // scope
    m_hasHit = true;
}

bool IsLuaBytecode(const std::string& code) {
    return !code.empty() && code[0] == LUA_SIGNATURE[0];
}

bool CompileScriptBytecode(const std::string& chunkName, const std::string& source, bool gdscript,
                           std::vector<uint8_t>& out, std::string* error) {
    std::string code = source;
    if (gdscript) {
        std::string tr;
        code = GDScriptToLua(source, &tr);
        if (!tr.empty()) { if (error) *error = "GDScript: " + tr; return false; }
    }
    lua_State* C = luaL_newstate();
    if (!C) { if (error) *error = "cannot create Lua state"; return false; }
    bool ok = false;
    if (luaL_loadbuffer(C, code.data(), code.size(), ("@" + chunkName).c_str()) != LUA_OK) {
        if (error) *error = lua_tostring(C, -1) ? lua_tostring(C, -1) : "compile error";
    } else {
        out.clear();
        auto writer = [](lua_State*, const void* p, size_t sz, void* ud) -> int {
            auto* v = (std::vector<uint8_t>*)ud;
            v->insert(v->end(), (const uint8_t*)p, (const uint8_t*)p + sz);
            return 0;
        };
        ok = lua_dump(C, writer, &out, 1) == 0;   // strip debug info: no source text survives
        if (!ok && error) *error = "lua_dump failed";
    }
    lua_close(C);
    return ok;
}

void ScriptSystem::Report(const std::string& msg, bool isError) {
    if (isError) { ++m_errors; STRATA_ERROR("[lua] {}", msg); }
    else STRATA_INFO("[lua] {}", msg);
    if (m_sink) m_sink(msg, isError);
}

bool ScriptSystem::RunString(const std::string& code, std::string* error) {
    // Bytecode holds NUL bytes, so load by length rather than as a C string.
    if (luaL_loadbuffer(L, code.data(), code.size(), IsLuaBytecode(code) ? "=bytecode" : code.c_str()) != LUA_OK ||
        lua_pcall(L, 0, LUA_MULTRET, 0) != LUA_OK) {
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
    if ((ext == "gd" || ext == "gds") && !IsLuaBytecode(code)) {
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

// Hot reload: re-runs the script in a scratch environment and copies only its functions into the live
// environment, so data fields set at runtime survive. Upvalue locals of replaced functions restart.
int ScriptSystem::ReloadScript(const std::string& scriptPath) {
    if (!m_scene) return 0;
    fs::Path path = AssetManager::Get().Resolve(scriptPath);
    if (!fs::IsFile(path)) return 0;
    std::string code = fs::ReadText(path);
    std::string ext = Lower(fs::Extension(path));
    if ((ext == "gd" || ext == "gds") && !IsLuaBytecode(code)) {
        std::string te; code = GDScriptToLua(code, &te);
        if (!te.empty()) { Report("hot reload " + scriptPath + ": GDScript: " + te, true); return 0; }
    }
    int count = 0;
    for (auto& o : m_scene->Objects()) {
        auto* sc = o->Get<ScriptComponent>();
        if (!sc || sc->scriptPath != scriptPath || sc->runtimeEnvRef < 0) continue;
        if (luaL_loadbuffer(L, code.data(), code.size(), ("@" + scriptPath).c_str()) != LUA_OK) {
            Report("hot reload " + scriptPath + ": " + (lua_tostring(L, -1) ? lua_tostring(L, -1) : "error"), true);
            lua_pop(L, 1);
            return count;   // syntax error: keep running the old code
        }
        // Run the new chunk directly in the live environment so its closures share it, then put back
        // every non-function value it overwrote (top-level `count = 0` must not reset runtime state).
        lua_rawgeti(L, LUA_REGISTRYINDEX, sc->runtimeEnvRef);     // [chunk, env]
        lua_newtable(L);                                          // [chunk, env, saved]
        lua_pushnil(L);
        while (lua_next(L, -3)) {
            if (!lua_isfunction(L, -1)) { lua_pushvalue(L, -2); lua_insert(L, -2); lua_rawset(L, -4); }
            else lua_pop(L, 1);
        }
        lua_pushvalue(L, -2);                                     // [chunk, env, saved, env]
        lua_setupvalue(L, -4, 1);                                 // chunk._ENV = env -> [chunk, env, saved]
        lua_rotate(L, -3, -1);                                    // [env, saved, chunk]
        bool ok = lua_pcall(L, 0, 0, 0) == LUA_OK;                // [env, saved] or [env, saved, err]
        if (!ok) {
            Report(o->name + ": hot reload: " + (lua_tostring(L, -1) ? lua_tostring(L, -1) : "error"), true);
            lua_pop(L, 1);
        }
        lua_pushnil(L);
        while (lua_next(L, -2)) { lua_pushvalue(L, -2); lua_insert(L, -2); lua_rawset(L, -5); }
        lua_pop(L, 2);
        if (!ok) continue;
        sc->failed = false; sc->lastError.clear();
        ++count;
    }
    if (count) Report("hot reloaded " + scriptPath + " (" + std::to_string(count) + " object" + (count == 1 ? "" : "s") + ")", false);
    return count;
}

namespace {
// pcall message handler: keeps the message and appends a Lua traceback for the exception log.
int TracebackHandler(lua_State* L) {
    const char* m = lua_tostring(L, 1);
    luaL_traceback(L, L, m ? m : "error", 1);
    return 1;
}
void SplitTraceback(const std::string& full, std::string& msg, std::string& tb) {
    size_t i = full.find("\nstack traceback:");
    if (i == std::string::npos) { msg = full; tb.clear(); return; }
    msg = full.substr(0, i); tb = full.substr(i + 1);
}
} // namespace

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
    int nargs = 1 + (extraArgs ? 1 : 0);
    int base = lua_gettop(L) - nargs - 1;   // function index
    lua_pushcfunction(L, TracebackHandler);
    lua_insert(L, base);
    int rc;
    {
        TimerScope ts("script:" + sc->scriptPath);
        rc = lua_pcall(L, nargs, 0, base);
    }
    lua_remove(L, base);
    if (rc != LUA_OK) {
        std::string e, tb;
        SplitTraceback(lua_tostring(L, -1) ? lua_tostring(L, -1) : "error", e, tb);
        lua_pop(L, 1);
        sc->failed = true;
        sc->lastError = e;
        Exceptions().Add(obj.name + "." + fn, e, tb);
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

void ScriptSystem::DispatchUIEvents() {
    if (m_uiPending.empty() || !L) { m_uiPending.clear(); return; }
    std::vector<UIFired> fired; fired.swap(m_uiPending);
    for (const auto& f : fired) {
        lua_getglobal(L, "Events");
        if (!lua_istable(L, -1)) { lua_pop(L, 1); continue; }
        lua_getfield(L, -1, "emit"); lua_remove(L, -2);
        lua_pushstring(L, f.target.c_str());
        lua_pushstring(L, f.widget.c_str());
        lua_pushnumber(L, f.value);
        lua_pushstring(L, f.text.c_str());
        if (lua_pcall(L, 4, 1, 0) != LUA_OK) { Report(lua_tostring(L, -1), true); }
        lua_pop(L, 1);
    }
}

void ScriptSystem::Update(Scene& scene, float dt) {
    m_scene = &scene;
    m_hud.clear();
    DispatchUIEvents();
    std::vector<GameObject*> objs;
    for (auto& o : scene.Objects()) if (o->ActiveInHierarchy() && o->Get<ScriptComponent>()) objs.push_back(o.get());
    for (auto* o : objs) if (!o->pendingDestroy) CallHook(*o, "update", 1, nullptr, dt);

    // Timers: collect the due ones first so callbacks may add or cancel timers.
    std::vector<int> due;
    for (auto& t : m_timers) {
        t.remaining -= dt;
        if (t.remaining <= 0) due.push_back(t.id);
    }
    for (int id : due) {
        auto it = std::find_if(m_timers.begin(), m_timers.end(), [&](const TimerEntry& t) { return t.id == id; });
        if (it == m_timers.end()) continue;   // cancelled by an earlier callback
        int ref = it->ref;
        if (it->repeat) it->remaining += std::max(it->interval, 0.001f);
        else { m_timers.erase(it); }
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
            Report(std::string("timer: ") + lua_tostring(L, -1), true);
            lua_pop(L, 1);
            CancelTimer(id);   // a failing repeating timer is dropped, like a failed script
        }
        if (std::none_of(m_timers.begin(), m_timers.end(), [&](const TimerEntry& t) { return t.ref == ref; }))
            luaL_unref(L, LUA_REGISTRYINDEX, ref);
    }
}

int ScriptSystem::AddTimer(float seconds, bool repeat) {
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    TimerEntry t{m_nextTimer++, std::max(seconds, 0.0f), std::max(seconds, 0.0f), repeat, ref};
    m_timers.push_back(t);
    return t.id;
}

void ScriptSystem::CancelTimer(int id) {
    for (size_t i = 0; i < m_timers.size(); ++i)
        if (m_timers[i].id == id) {
            luaL_unref(L, LUA_REGISTRYINDEX, m_timers[i].ref);
            m_timers.erase(m_timers.begin() + i);
            return;
        }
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
