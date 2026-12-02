// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/GameConsole.h"
#include "Core/Log.h"
#include "Core/Time.h"
#include "Physics/CharacterMotor.h"
#include "Runtime/Runtime.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <format>
#include <sstream>

namespace strata {

namespace {
std::vector<std::string> Tokenize(const std::string& line) {
    std::vector<std::string> out;
    std::istringstream ss(line);
    std::string t;
    while (ss >> t) out.push_back(t);
    return out;
}
bool Flag(const std::vector<std::string>& t, bool cur) {
    if (t.size() < 2) return !cur;
    return t[1] == "1" || t[1] == "true" || t[1] == "on";
}
struct Cmd { const char* name; const char* args; const char* help; bool cheat; };
const Cmd kCmds[] = {
    {"help", "", "List commands", false},
    {"clear", "", "Clear the console", false},
    {"echo", "<text>", "Print text", false},
    {"sv_cheats", "[0|1]", "Allow cheat commands", false},
    {"noclip", "", "Fly through walls (WASD, Space up, Ctrl down, Shift fast)", true},
    {"noclip_speed", "<n>", "Noclip speed in m/s", true},
    {"god", "", "Toggle god mode (script var cheat_god)", true},
    {"notarget", "", "Enemies ignore you (script var cheat_notarget)", true},
    {"timescale", "<n>", "Game speed multiplier", true},
    {"gravity", "<n>", "Scene gravity (default -9.81)", true},
    {"setpos", "<x> <y> <z>", "Teleport the player", true},
    {"getpos", "", "Print the player position", false},
    {"ent_list", "", "List objects in the scene", true},
    {"ent_find", "<text>", "Find objects by name", true},
    {"map", "<scene path>", "Load a scene", true},
    {"restart", "", "Restart the current scene", false},
    {"cl_showfps", "[0|1]", "Show the FPS counter", false},
    {"cl_showcontroller", "[0|1]", "Show the character controller debug view", false},
    {"quit", "", "Quit the game", false},
};
} // namespace

void GameConsole::Exec(Runtime& rt, Scene& scene, const std::string& line) {
    auto t = Tokenize(line);
    if (t.empty()) return;
    Print("> " + line);
    const std::string& c = t[0];
    auto& ch = rt.GetCheats();
    for (const Cmd& k : kCmds)
        if (c == k.name && k.cheat && !ch.enabled) { Print("Can't use cheat command " + c + " with sv_cheats 0"); return; }

    if (c == "help") {
        for (const Cmd& k : kCmds) Print(std::format("  {} {} - {}{}", k.name, k.args, k.help, k.cheat ? " [cheat]" : ""));
    } else if (c == "clear") {
        m_lines.clear();
    } else if (c == "echo") {
        Print(line.size() > 5 ? line.substr(5) : "");
    } else if (c == "sv_cheats") {
        ch.enabled = Flag(t, ch.enabled);
        if (!ch.enabled) { rt.SetNoclip(false); ch.god = ch.notarget = false; }
        Print(std::format("sv_cheats = {}", ch.enabled ? 1 : 0));
    } else if (c == "noclip") {
        rt.SetNoclip(!ch.noclip);
        Print(ch.noclip ? "noclip ON" : "noclip OFF");
    } else if (c == "noclip_speed" && t.size() > 1) {
        ch.noclipSpeed = std::max(0.5f, (float)atof(t[1].c_str()));
    } else if (c == "god" || c == "notarget") {
        bool& f = c == "god" ? ch.god : ch.notarget;
        f = !f;
        rt.Scripts().Vars()["cheat_" + c] = f;
        Print(std::format("{} {}", c, f ? "ON" : "OFF"));
    } else if (c == "timescale" && t.size() > 1) {
        Time::SetTimeScale(std::clamp((float)atof(t[1].c_str()), 0.01f, 10.0f));
        Print(std::format("timescale = {}", Time::TimeScale()));
    } else if (c == "gravity" && t.size() > 1) {
        scene.settings.gravity.y = (float)atof(t[1].c_str());
    } else if (c == "setpos" && t.size() > 3) {
        if (GameObject* p = scene.Find("Player")) {
            Vec3 pos((float)atof(t[1].c_str()), (float)atof(t[2].c_str()), (float)atof(t[3].c_str()));
            if (auto* cc = p->Get<CharacterController>()) CharacterMotor::Teleport(*cc, pos);
            else p->transform.position = pos;
            if (auto* rb = p->Get<Rigidbody>()) rb->velocity = Vec3(0, 0, 0);
        } else Print("No object named Player");
    } else if (c == "getpos") {
        if (GameObject* p = scene.Find("Player")) {
            Vec3 w = p->transform.WorldPosition();
            Print(std::format("{:.2f} {:.2f} {:.2f}", w.x, w.y, w.z));
        } else Print("No object named Player");
    } else if (c == "ent_list" || c == "ent_find") {
        int n = 0;
        std::string q = t.size() > 1 ? t[1] : "";
        for (auto& o : scene.Objects())
            if (q.empty() || o->name.find(q) != std::string::npos) { Print("  " + o->name); if (++n >= 200) break; }
        Print(std::format("{} object(s)", n));
    } else if (c == "map" && t.size() > 1) {
        rt.RequestSceneLoad(t[1]);
    } else if (c == "restart") {
        m_restart = true;
    } else if (c == "cl_showfps") {
        m_showFps = Flag(t, m_showFps);
    } else if (c == "cl_showcontroller") {
        rt.SetControllerDebugAll(Flag(t, rt.ControllerDebugAll()));
        Print(std::format("cl_showcontroller = {}", rt.ControllerDebugAll() ? 1 : 0));
    } else if (c == "quit") {
        rt.RequestQuit();
    } else {
        Print("Unknown command: " + c + " (try help)");
    }
}

void GameConsole::Draw(Runtime& rt, Scene& scene) {
    ImGuiIO& io = ImGui::GetIO();
    if (m_showFps) {
        ImGui::SetNextWindowPos(ImVec2(8, 8));
        ImGui::SetNextWindowBgAlpha(0.4f);
        ImGui::Begin("##fps", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::Text("%.0f fps", io.Framerate);
        ImGui::End();
    }
    if (!m_open) return;
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, io.DisplaySize.y * 0.45f));
    ImGui::SetNextWindowBgAlpha(0.88f);
    ImGui::Begin("##gameconsole", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    float inputH = ImGui::GetFrameHeightWithSpacing();
    ImGui::BeginChild("##log", ImVec2(0, -inputH));
    for (auto& l : m_lines) ImGui::TextUnformatted(l.c_str());
    if (m_scroll) { ImGui::SetScrollHereY(1.0f); m_scroll = false; }
    ImGui::EndChild();
    ImGui::SetNextItemWidth(-1);
    if (m_focus) { ImGui::SetKeyboardFocusHere(); m_focus = false; }
    auto histCb = [](ImGuiInputTextCallbackData* d) -> int {
        auto* self = static_cast<GameConsole*>(d->UserData);
        if (self->m_history.empty()) return 0;
        if (d->EventKey == ImGuiKey_UpArrow) self->m_histPos = self->m_histPos < 0 ? (int)self->m_history.size() - 1 : std::max(0, self->m_histPos - 1);
        else if (self->m_histPos >= 0) self->m_histPos = self->m_histPos + 1 >= (int)self->m_history.size() ? -1 : self->m_histPos + 1;
        d->DeleteChars(0, d->BufTextLen);
        if (self->m_histPos >= 0) d->InsertChars(0, self->m_history[self->m_histPos].c_str());
        return 0;
    };
    if (ImGui::InputText("##cmd", &m_input, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackHistory, histCb, this)) {
        if (!m_input.empty()) { m_history.push_back(m_input); Exec(rt, scene, m_input); }
        m_input.clear();
        m_histPos = -1;
        m_focus = true;
    }
    ImGui::End();
}

} // namespace strata
