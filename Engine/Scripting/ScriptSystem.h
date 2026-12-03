// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <functional>
#include <string>
#include <vector>
#include "Core/Json.h"
#include "AI/Navigation.h"
#include "UI/UITools.h"

struct lua_State;
struct lua_Debug;

namespace strata {

class Scene;
class GameObject;
class PhysicsWorld;

// Lua 5.4 scripting. Each ScriptComponent gets its own environment table, so
// scripts may define globals `init(self)`, `update(self, dt)` and
// `onCollision(self, other)` without clashing. A script that raises an error is
// disabled (component.failed) and the message is reported through the sink.
// One immediate-mode HUD draw call queued by Lua (Hud.text/rect/bar).
struct HudCmd {
    enum class Kind { Text, Rect, Bar } kind = Kind::Text;
    float x = 0, y = 0, w = 0, h = 0, size = 18, frac = 1;
    float color[4] = {1, 1, 1, 1};
    std::string text;
};

class ScriptSystem {
public:
    using Sink = std::function<void(const std::string&, bool isError)>;

    ScriptSystem();
    ~ScriptSystem();
    ScriptSystem(const ScriptSystem&) = delete;
    ScriptSystem& operator=(const ScriptSystem&) = delete;

    void SetSink(Sink s) { m_sink = std::move(s); }
    void SetPhysics(PhysicsWorld* p) { m_physics = p; }

    // Loads and runs init() for every active object with a script.
    void Start(Scene& scene);
    void Update(Scene& scene, float dt);
    void OnCollision(GameObject* a, GameObject* b);
    void Stop(Scene* scene);   // releases environments and resets the Lua state

    // Hot reload: replaces the functions of every running instance of `scriptPath`; data is kept.
    // Returns the number of objects updated (0 on a syntax error, which leaves the old code running).
    int ReloadScript(const std::string& scriptPath);

    // Runs a snippet in the global environment (console `lua` command / tests).
    bool RunString(const std::string& code, std::string* error = nullptr);

    // Timer.after / Timer.every. Callbacks are Lua registry refs, ticked in Update.
    int AddTimer(float seconds, bool repeat);   // expects the callback on top of the Lua stack (pops it)
    void CancelTimer(int id);
    int TimerCount() const { return (int)m_timers.size(); }

    // Persistent game variables (Save.set/get). They survive scene changes and are stored in .strsave files.
    NavGrid& Nav() { return m_nav; }
    Json& Vars() { return m_vars; }
    void SetVars(const Json& v) { m_vars = v.is_object() ? v : Json::object(); }

    // Requests raised from Lua (Game.loadScene / Game.quit); the Runtime consumes them.
    bool TakeSceneRequest(std::string& path) {
        if (m_sceneRequest.empty()) return false;
        path = std::move(m_sceneRequest); m_sceneRequest.clear(); return true;
    }
    bool TakeQuitRequest() { bool q = m_quitRequest; m_quitRequest = false; return q; }
    void RequestScene(const std::string& p) { m_sceneRequest = p; }
    void RequestQuit() { m_quitRequest = true; }

    // HUD queue: rebuilt every Update, drawn by DrawScriptHud.
    const std::vector<HudCmd>& Hud() const { return m_hud; }
    void PushHud(const HudCmd& c) { if (m_hud.size() < 2048) m_hud.push_back(c); }
    void SetHudViewport(float w, float h) { m_hudW = w; m_hudH = h; }
    float HudWidth() const { return m_hudW; }
    float HudHeight() const { return m_hudH; }

    // Game UI (.strataui): updated and drawn by DrawScriptHud; widget events reach scripts via Events.emit.
    UIRuntime& UI() {
        if (!m_uiSink) { m_uiSink = true; m_ui.SetEmitSink([this](const UIFired& f) { if (m_uiPending.size() < 256) m_uiPending.push_back(f); }); }
        return m_ui;
    }

    // Debugger: line breakpoints keyed by project-relative script path (1-based lines).
    // A hit records a snapshot and raises BreakHit(); the host pauses the simulation after the frame.
    struct BreakHit {
        std::string script; int line = 0;
        std::vector<std::pair<std::string, std::string>> locals;
        std::vector<std::pair<std::string, std::string>> watches;
        struct Frame { std::string func, script; int line = 0; };
        std::vector<Frame> stack;   // innermost first
    };
    void SetBreakpoints(const std::vector<std::pair<std::string, int>>& bps);
    void SetWatches(const std::vector<std::string>& exprs) { m_watches = exprs; }
    bool TakeBreakHit(BreakHit& out);

    int ErrorCount() const { return m_errors; }
    Scene* CurrentScene() const { return m_scene; }
    PhysicsWorld* Physics() const { return m_physics; }
    void Report(const std::string& msg, bool isError);
    void DispatchUIEvents();

private:
    void Reset();
    bool LoadScript(GameObject& obj);
    void CallHook(GameObject& obj, const char* fn, int extraArgs, GameObject* other, float dt);

    void InstallHook();
public:
    void OnLine(lua_Debug* ar);
private:

    std::vector<std::pair<std::string, int>> m_breaks;
    std::vector<std::string> m_watches;
    bool m_hasHit = false;
    BreakHit m_hit;

    lua_State* L = nullptr;
    Scene* m_scene = nullptr;
    PhysicsWorld* m_physics = nullptr;
    Sink m_sink;
    int m_errors = 0;

    struct TimerEntry { int id; float remaining; float interval; bool repeat; int ref; };
    std::vector<TimerEntry> m_timers;
    int m_nextTimer = 1;
    Json m_vars = Json::object();
    NavGrid m_nav;
    std::string m_sceneRequest;
    bool m_quitRequest = false;
    std::vector<HudCmd> m_hud;
    UIRuntime m_ui;
    bool m_uiSink = false;
    std::vector<UIFired> m_uiPending;
    float m_hudW = 1280, m_hudH = 720;
};

// True when `code` is precompiled Lua bytecode (produced by CompileScriptBytecode).
bool IsLuaBytecode(const std::string& code);

// Compiles a script (.lua, or .gd/.gds via GDScript translation) to stripped Lua bytecode.
// `chunkName` is the project-relative path used in error messages at runtime.
bool CompileScriptBytecode(const std::string& chunkName, const std::string& source, bool gdscript,
                           std::vector<uint8_t>& out, std::string* error = nullptr);

} // namespace strata
