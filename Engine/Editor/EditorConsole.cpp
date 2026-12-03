// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Developer console: toggled with ~, real commands, history, autocomplete, filter.
#include "Editor/EditorApp.h"
#include "Editor/EditorActions.h"
#include "Core/Log.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>
#include <cctype>
#include <cfloat>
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
    return {"asset_list", "asset_unused", "clear", "editor_reload", "help", "object_create", "object_delete", "object_list",
            "quit", "r_vsync", "r_wireframe", "scene_list", "scene_load", "scene_save",
            "show_fps", "status", "version"};
}

const std::vector<CommandInfo>& EditorApp::CommandTable() {
    static const std::vector<CommandInfo> table = {
        {"asset_list", "[filter]", "List project assets with size and kind", false},
        {"asset_unused", "", "List assets no scene, script or asset mentions by name", false},
        {"clear", "", "Clear the console log", false},
        {"editor_reload", "", "Drop cached assets; scripts reload on next Play", false},
        {"help", "", "List all console commands", false},
        {"object_create", "[kind]", "Create an object: empty folder cube sphere cylinder plane light_dir light_point light_spot camera", false},
        {"object_delete", "<name>", "Delete the object with this name", true},
        {"object_list", "", "List every object in the scene", false},
        {"quit", "", "Quit the editor", false},
        {"r_vsync", "[0|1]", "Toggle or set vertical sync", false},
        {"r_wireframe", "[0|1]", "Toggle or set wireframe rendering", false},
        {"scene_list", "", "List scenes in the open project", false},
        {"scene_load", "<path>", "Open a scene by project-relative path", true},
        {"scene_save", "[path]", "Save the scene (optionally to a new path)", false},
        {"show_fps", "[0|1]", "Toggle or set the FPS counter", false},
        {"status", "", "Print project, scene, mode and frame stats", false},
        {"version", "", "Print the engine version", false},
    };
    return table;
}

void EditorApp::OpenCommandPalette() {
    palette.open = true;
    palette.focus = true;
    palette.query.clear();
    palette.selected = 0;
    palette.hint.clear();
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
    } else if (c == "asset_list" || c == "asset_unused") {
        if (!inProject) { STRATA_WARN("No project open"); return; }
        std::vector<fs::DirEntry> files;
        for (auto& e : fs::ListDirectory(project.AssetsDir(), true))
            if (!e.isDirectory) files.push_back(e);
        if (c == "asset_list") {
            int n = 0;
            for (auto& f : files) {
                std::string rel = AssetManager::Get().MakeRelative(f.path);
                if (t.size() > 1 && rel.find(t[1]) == std::string::npos) continue;
                STRATA_INFO("  {}  ({} bytes)", rel, f.size); ++n;
            }
            STRATA_INFO("{} asset(s)", n);
        } else {
            // Cheap reference scan: concatenate every text-like asset and look for each file name.
            std::string corpus;
            for (auto& f : files) {
                std::string ext = fs::Extension(f.path);
                if (ext == "strscene" || ext == "lua" || ext == "gd" || ext == "json" || ext == "strweapon" || ext == "strmat" || ext == "mtl")
                    corpus += fs::ReadText(f.path) + "\n";
            }
            int n = 0;
            for (auto& f : files) {
                std::string name = fs::FileName(f.path);
                if (corpus.find(name) != std::string::npos) continue;
                if (ClassifyAsset(f.path) == AssetKind::Scene) continue;
                STRATA_INFO("  {}", AssetManager::Get().MakeRelative(f.path)); ++n;
            }
            STRATA_INFO("{} unreferenced asset(s) (name-based scan; check before deleting)", n);
        }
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
        else STRATA_WARN("Unknown kind '{}' (empty folder cube sphere cylinder plane light_dir light_point light_spot camera)", kind);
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

void EditorApp::RunAction(const std::string& id) {
    bool editing = play == PlayState::Edit;
    bool canBuild = inProject && editing;
    auto need = [&](bool ok, const char* why) { if (!ok) STRATA_WARN("{}", why); return ok; };
    if (id == "file.new_scene") { if (need(inProject && editing, "Open a project and stop play mode first")) NewScene(); }
    else if (id == "file.save") { if (need(inProject && editing, "Open a project and stop play mode first")) SaveScene(); }
    else if (id == "edit.undo") { if (need(editing, "Stop play mode to undo")) Undo(); }
    else if (id == "edit.redo") { if (need(editing, "Stop play mode to redo")) Redo(); }
    else if (id == "edit.duplicate") { if (need(editing, "Stop play mode to edit")) DuplicateSelection(); }
    else if (id == "edit.delete") { if (need(editing, "Stop play mode to edit")) DeleteSelection(); }
    else if (id == "edit.focus") FocusSelection();
    else if (id == "play.play") { if (editing) Play(); }
    else if (id == "play.pause") Pause();
    else if (id == "play.stop") { if (!editing) Stop(); }
    else if (id == "build.export") { if (need(canBuild, "Open a project and stop play mode first")) ExportStandaloneBuild(true); }
    else if (id == "build.compile") { if (need(canBuild, "Open a project and stop play mode first")) CompileGameBuild(true); }
    else if (id == "build.run") { if (need(canBuild, "Open a project and stop play mode first")) BuildAndRun(); }
    else if (id == "window.hierarchy") showHierarchy = !showHierarchy;
    else if (id == "window.inspector") showInspector = !showInspector;
    else if (id == "window.browser") showBrowser = !showBrowser;
    else if (id == "window.assets") showAssets = !showAssets;
    else if (id == "window.console") console.open = !console.open;
    else if (id == "window.output") showOutput = !showOutput;
    else if (id == "window.profiler") showProfiler = !showProfiler;
    else if (id == "window.sceneinspector") showSceneInspector = !showSceneInspector;
    else if (id == "window.buildlog") showBuildLog = !showBuildLog;
    else if (id == "window.notifications") showNotifications = !showNotifications;
    else if (id == "window.preferences") showPreferences = true;
    else if (id == "window.shortcuts") showShortcuts = true;
    else if (id == "window.reset_layout") ApplyWorkspace(activeWorkspace);
    else STRATA_WARN("Unknown action '{}'", id);
}

void EditorApp::DrawCommandPalette() {
    if (!palette.open) return;
    // Case-insensitive match on name or description; name prefix hits sort first.
    auto lower = [](std::string v) {
        for (auto& ch : v) ch = (char)std::tolower((unsigned char)ch);
        return v;
    };
    std::string q = lower(palette.query);
    // A hit is either a console command or a menu action (exactly one pointer is set).
    struct Hit { const CommandInfo* cmd; const EditorAction* act; };
    auto hitName = [](const Hit& h) { return std::string(h.cmd ? h.cmd->name : h.act->title); };
    std::vector<Hit> hits;
    for (const auto& a : EditorActions())
        if (ActionMatches(a, palette.query)) hits.push_back({nullptr, &a});
    for (const auto& c : CommandTable())
        if (q.empty() || lower(c.name).find(q) != std::string::npos || lower(c.desc).find(q) != std::string::npos)
            hits.push_back({&c, nullptr});
    std::stable_sort(hits.begin(), hits.end(), [&](const Hit& a, const Hit& b) {
        return (lower(hitName(a)).rfind(q, 0) == 0) > (lower(hitName(b)).rfind(q, 0) == 0);
    });
    if (hits.empty()) palette.selected = 0;
    else palette.selected = std::clamp(palette.selected, 0, (int)hits.size() - 1);

    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.18f},
                            ImGuiCond_Always, {0.5f, 0.0f});
    ImGui::SetNextWindowSize({std::min(560.0f, vp->WorkSize.x * 0.9f), 0}, ImGuiCond_Always);
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking |
                          ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    ImGui::SetNextWindowFocus();
    if (!ImGui::Begin("##command_palette", nullptr, fl)) { ImGui::End(); return; }

    bool run = false, move = false;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) palette.open = false;
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) { ++palette.selected; move = true; }
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) { --palette.selected; move = true; }
    if (!hits.empty()) palette.selected = std::clamp(palette.selected, 0, (int)hits.size() - 1);

    if (palette.focus) { ImGui::SetKeyboardFocusHere(); palette.focus = false; }
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputTextWithHint("##palette_q", "Type a command or action...", &palette.query, ImGuiInputTextFlags_EnterReturnsTrue))
        run = true;
    if (ImGui::IsItemEdited()) palette.selected = 0;
    ImGui::Separator();

    const Hit* chosen = nullptr;
    ImGui::BeginChild("##palette_list", {0, ImGui::GetTextLineHeightWithSpacing() * 10.0f});
    for (int i = 0; i < (int)hits.size(); ++i) {
        const Hit& h = hits[i];
        std::string label = h.cmd ? std::string(h.cmd->name) + (h.cmd->args[0] ? std::string(" ") + h.cmd->args : "")
                                  : std::string(h.act->title);
        ImGui::PushID(i);
        if (ImGui::Selectable(label.c_str(), i == palette.selected)) { palette.selected = i; chosen = &h; }
        ImGui::SameLine(240);
        if (h.cmd) ImGui::TextDisabled("%s", h.cmd->desc);
        else ImGui::TextDisabled("%s%s%s", h.act->category, h.act->keys[0] ? "  " : "", h.act->keys);
        if (move && i == palette.selected) ImGui::SetScrollHereY();
        ImGui::PopID();
    }
    if (hits.empty()) ImGui::TextDisabled("No matching commands or actions");
    ImGui::EndChild();
    palette.hint.clear();
    if (!hits.empty() && hits[palette.selected].cmd && hits[palette.selected].cmd->needsArgs)
        palette.hint = std::string("Needs an argument: ") + hits[palette.selected].cmd->name + " " +
                       hits[palette.selected].cmd->args + "  (Enter opens the console with it pre-typed)";
    if (!palette.hint.empty()) ImGui::TextColored({1.0f, 0.8f, 0.3f, 1.0f}, "%s", palette.hint.c_str());
    if (run && !hits.empty()) chosen = &hits[palette.selected];

    if (chosen && chosen->act) {
        palette.open = false;
        RunAction(chosen->act->id);
    } else if (chosen) {
        if (chosen->cmd->needsArgs) {
            // Needs an argument: hand over to the console with the name pre-typed.
            palette.open = false;
            console.open = true;
            console.focusInput = true;
            console.input = std::string(chosen->cmd->name) + " ";
            STRATA_INFO("{} {} - type the argument and press Enter", chosen->cmd->name, chosen->cmd->args);
        } else {
            palette.open = false;
            ExecCommand(chosen->cmd->name);
        }
    }
    ImGui::End();
}

void EditorApp::DrawConsole() {
    if (!console.open) return;
    // Floats by default (~ toggles it) but can be docked into the bottom panel. Position and
    // size only seed the first use; after that the user (and the ini) own them.
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImVec2 initSize(vp->WorkSize.x * 0.62f, vp->WorkSize.y * 0.42f);
    ImGui::SetNextWindowPos({vp->WorkPos.x + vp->WorkSize.x * 0.19f, vp->WorkPos.y + vp->WorkSize.y * 0.5f - initSize.y * 0.15f},
                            ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(initSize, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints({360, 160}, {FLT_MAX, FLT_MAX});
    // Dark terminal look in the spirit of classic game consoles.
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.06f, 0.05f, 0.95f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.02f, 0.03f, 0.02f, 0.90f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.12f, 0.13f, 0.10f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.20f, 0.22f, 0.15f, 1.0f));
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoCollapse;
    bool visible = ImGui::Begin("Console", &console.open, fl);
    ImGui::PopStyleColor(4);
    if (!visible) { ImGui::End(); return; }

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
