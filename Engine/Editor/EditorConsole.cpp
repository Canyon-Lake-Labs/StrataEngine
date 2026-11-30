// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Developer console: toggled with ~, real commands, history, autocomplete, filter.
#include "Editor/EditorApp.h"
#include "Core/Log.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>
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
bool ParseBool(const std::string& s, bool cur) {
    if (s == "1" || s == "true" || s == "on") return true;
    if (s == "0" || s == "false" || s == "off") return false;
    return !cur;
}
} // namespace

std::vector<std::string> EditorApp::CommandNames() const {
    return {"clear", "editor_reload", "help", "object_create", "object_delete", "object_list",
            "quit", "r_vsync", "r_wireframe", "scene_list", "scene_load", "scene_save",
            "show_fps", "status", "version"};
}

void EditorApp::ExecCommand(const std::string& line) {
    auto t = Tokenize(line);
    if (t.empty()) return;
    STRATA_INFO("> {}", line);
    const std::string& c = t[0];

    if (c == "help") {
        STRATA_INFO("Commands:");
        for (auto& n : CommandNames()) STRATA_INFO("  {}", n);
    } else if (c == "clear") {
        Log::ClearHistory();
    } else if (c == "version") {
        STRATA_INFO("Strata Engine {} (Canyon Lake Labs)", STRATA_VERSION);
    } else if (c == "quit") {
        quit = true;
    } else if (c == "status") {
        STRATA_INFO("project: {}", inProject ? project.name : "<none>");
        STRATA_INFO("scene: {} ({} objects){}", scene.name, scene.ObjectCount(), sceneModified ? " [modified]" : "");
        STRATA_INFO("mode: {}", play == PlayState::Edit ? "edit" : play == PlayState::Playing ? "playing" : "paused");
        STRATA_INFO("fps: {:.1f}  draw calls: {}", fps, renderer.DrawCalls());
    } else if (c == "scene_list") {
        if (!inProject) { STRATA_WARN("No project open"); return; }
        int n = 0;
        for (auto& e : fs::ListDirectory(project.AssetsDir(), true))
            if (!e.isDirectory && ClassifyAsset(e.path) == AssetKind::Scene) {
                STRATA_INFO("  {}", AssetManager::Get().MakeRelative(e.path)); ++n;
            }
        STRATA_INFO("{} scene(s)", n);
    } else if (c == "scene_load") {
        if (t.size() < 2) STRATA_WARN("usage: scene_load <path>");
        else if (play != PlayState::Edit) STRATA_WARN("Stop play mode first");
        else OpenScene(t[1]);
    } else if (c == "scene_save") {
        if (t.size() >= 2) SaveSceneAs(t[1]); else SaveScene();
    } else if (c == "object_list") {
        for (auto& o : scene.Objects())
            STRATA_INFO("  {}{}", o->name, o->transform.parent ? "  (child of " + o->transform.parent->name + ")" : "");
        STRATA_INFO("{} object(s)", scene.ObjectCount());
    } else if (c == "object_create") {
        std::string kind = t.size() >= 2 ? t[1] : "empty";
        if (play != PlayState::Edit) { STRATA_WARN("Stop play mode first"); return; }
        if (auto* o = CreateObject(kind)) STRATA_INFO("Created '{}'", o->name);
        else STRATA_WARN("Unknown kind '{}' (empty cube sphere cylinder plane light_dir light_point light_spot camera)", kind);
    } else if (c == "object_delete") {
        if (t.size() < 2) { STRATA_WARN("usage: object_delete <name>"); return; }
        if (play != PlayState::Edit) { STRATA_WARN("Stop play mode first"); return; }
        if (auto* o = scene.Find(t[1])) {
            scene.Select(o);
            DeleteSelection();
            STRATA_INFO("Deleted '{}'", t[1]);
        } else STRATA_WARN("No object named '{}'", t[1]);
    } else if (c == "show_fps") {
        showFps = ParseBool(t.size() > 1 ? t[1] : "", showFps);
        STRATA_INFO("show_fps = {}", showFps ? 1 : 0);
    } else if (c == "r_wireframe") {
        rs.wireframe = ParseBool(t.size() > 1 ? t[1] : "", rs.wireframe);
        STRATA_INFO("r_wireframe = {}", rs.wireframe ? 1 : 0);
    } else if (c == "r_vsync") {
        bool v = ParseBool(t.size() > 1 ? t[1] : "", window.GetVSync());
        window.SetVSync(v);
        STRATA_INFO("r_vsync = {}", v ? 1 : 0);
    } else if (c == "editor_reload") {
        // Scripts are re-read from disk every time play mode starts; reloading
        // here also drops cached assets so edited files are picked up.
        AssetManager::Get().Clear();
        STRATA_INFO("Asset caches cleared; scripts reload on next Play");
    } else {
        STRATA_WARN("Unknown command '{}'. Type 'help'.", c);
    }
}

void EditorApp::DrawConsole() {
    if (!console.open) return;
    ImGuiViewport* vp = ImGui::GetMainViewport();
    float h = vp->WorkSize.y * 0.4f;
    ImGui::SetNextWindowPos({vp->WorkPos.x, vp->WorkPos.y + vp->WorkSize.y - h});
    ImGui::SetNextWindowSize({vp->WorkSize.x, h});
    ImGui::SetNextWindowBgAlpha(0.94f);
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                          ImGuiWindowFlags_NoDocking;
    if (!ImGui::Begin("Console  (~ to close)", &console.open, fl)) { ImGui::End(); return; }

    if (ImGui::Button("Clear")) Log::ClearHistory();
    ImGui::SameLine(); ImGui::Checkbox("Info", &console.showInfo);
    ImGui::SameLine(); ImGui::Checkbox("Warn", &console.showWarn);
    ImGui::SameLine(); ImGui::Checkbox("Error", &console.showError);
    ImGui::SameLine(); ImGui::SetNextItemWidth(200);
    ImGui::InputTextWithHint("##filter", "filter", &console.filter);

    float footer = ImGui::GetFrameHeightWithSpacing() * 1.2f;
    ImGui::BeginChild("##log", {0, -footer}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    for (auto& e : Log::History()) {
        bool isErr = e.level >= LogLevel::Error, isWarn = e.level == LogLevel::Warn;
        if (isErr ? !console.showError : isWarn ? !console.showWarn : !console.showInfo) continue;
        if (!console.filter.empty() && e.message.find(console.filter) == std::string::npos) continue;
        ImVec4 col = isErr ? ImVec4(1, 0.4f, 0.4f, 1) : isWarn ? ImVec4(1, 0.8f, 0.3f, 1) : ImVec4(0.85f, 0.85f, 0.85f, 1);
        ImGui::TextColored(col, "[%s] %s", e.timestamp.c_str(), e.message.c_str());
    }
    if (console.scrollToEnd && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();

    // Autocomplete candidates for the first word.
    console.suggestions.clear();
    if (!console.input.empty() && console.input.find(' ') == std::string::npos)
        for (auto& n : CommandNames())
            if (n.rfind(console.input, 0) == 0 && n != console.input) console.suggestions.push_back(n);

    struct Cb {
        static int Run(ImGuiInputTextCallbackData* d) {
            auto* ed = static_cast<EditorApp*>(d->UserData);
            auto& cs = ed->console;
            if (d->EventFlag == ImGuiInputTextFlags_CallbackCompletion) {
                if (cs.suggestions.size() >= 1) {
                    d->DeleteChars(0, d->BufTextLen);
                    d->InsertChars(0, cs.suggestions[0].c_str());
                    d->InsertChars(d->CursorPos, " ");
                }
            } else if (d->EventFlag == ImGuiInputTextFlags_CallbackHistory && !cs.history.empty()) {
                int n = (int)cs.history.size();
                if (d->EventKey == ImGuiKey_UpArrow) cs.historyPos = cs.historyPos < 0 ? n - 1 : std::max(0, cs.historyPos - 1);
                else if (d->EventKey == ImGuiKey_DownArrow) cs.historyPos = cs.historyPos < 0 ? -1 : (cs.historyPos + 1 >= n ? -1 : cs.historyPos + 1);
                d->DeleteChars(0, d->BufTextLen);
                if (cs.historyPos >= 0) d->InsertChars(0, cs.history[cs.historyPos].c_str());
            }
            return 0;
        }
    };
    ImGui::SetNextItemWidth(-1);
    if (console.focusInput) { ImGui::SetKeyboardFocusHere(); console.focusInput = false; }
    ImGuiInputTextFlags f = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCompletion |
                            ImGuiInputTextFlags_CallbackHistory;
    if (ImGui::InputText("##cmd", &console.input, f, Cb::Run, this)) {
        std::string line = console.input;
        console.input.clear();
        console.historyPos = -1;
        if (!line.empty()) { console.history.push_back(line); ExecCommand(line); }
        console.focusInput = true;
    }
    if (!console.suggestions.empty()) {
        std::string s = "Tab: ";
        for (size_t i = 0; i < console.suggestions.size() && i < 6; ++i) s += console.suggestions[i] + "  ";
        ImGui::TextDisabled("%s", s.c_str());
    }
    ImGui::End();
}

} // namespace strata
