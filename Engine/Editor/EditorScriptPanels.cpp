// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Script editor side panels: find/replace bar, problems and references, debugger.
#include "Editor/ScriptEditorUI.h"
#include "Assets/AssetManager.h"
#include "Core/DebugTools.h"
#include <algorithm>
#include <cstdio>
#include <imgui.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

namespace strata {
namespace scriptui {

static bool SamePath(const std::string& chunk, const std::string& path) {
    std::string a = !chunk.empty() && chunk[0] == '@' ? chunk.substr(1) : chunk;
    if (a.empty() || path.empty()) return false;
    auto ends = [](const std::string& s, const std::string& e) { return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0; };
    return ends(a, path) || ends(path, a);
}

bool HitIsActive(EditorApp& app) {
    auto& u = app.scriptUI;
    if (!u.hasHit) return false;
    if (SamePath(u.hit.script, app.scriptEditorPath)) return true;
    return SamePath(u.hit.script, AssetManager::Get().MakeRelative(app.scriptEditorPath));
}

void DrawFindBar(EditorApp& app) {
    auto& u = app.scriptUI;
    if (!u.showFind) return;
    if (u.focusFind) { ImGui::SetKeyboardFocusHere(); u.focusFind = false; }
    ImGui::SetNextItemWidth(180);
    bool enter = ImGui::InputText("##find", &u.findText, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine(); ImGui::SetNextItemWidth(160);
    ImGui::InputTextWithHint("##repl", "Replace with", &u.replaceText);
    auto hits = FindAll(app.scriptEditorText, u.findText, u.findOpts);
    if (!hits.empty()) u.findIndex = std::max(0, std::min(u.findIndex, (int)hits.size() - 1));
    auto goTo = [&](int idx) {
        if (hits.empty()) return;
        u.findIndex = (idx % (int)hits.size() + (int)hits.size()) % (int)hits.size();
        u.jumpOffset = hits[u.findIndex]; u.jumpSelectLen = (int)u.findText.size();
    };
    ImGui::SameLine(); if (ImGui::Button("Next") || enter) goTo(u.findIndex + (enter ? 1 : 1));
    ImGui::SameLine(); if (ImGui::Button("Prev")) goTo(u.findIndex - 1);
    ImGui::SameLine();
    if (ImGui::Button("Replace") && !hits.empty()) {
        int at = hits[u.findIndex];
        app.scriptEditorText.replace(at, u.findText.size(), u.replaceText);
        app.scriptEditorDirty = true; u.cacheValid = false;
        u.jumpOffset = at + (int)u.replaceText.size(); u.jumpSelectLen = 0;
    }
    ImGui::SameLine();
    if (ImGui::Button("Replace All") && !hits.empty()) {
        int n = 0;
        app.scriptEditorText = ReplaceAll(app.scriptEditorText, u.findText, u.replaceText, u.findOpts, &n);
        app.scriptEditorDirty = true; u.cacheValid = false;
        app.scriptEditorStatus = "Replaced " + std::to_string(n) + " occurrence(s).";
    }
    ImGui::SameLine(); ImGui::Checkbox("Aa", &u.findOpts.caseSensitive);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Match case");
    ImGui::SameLine(); ImGui::Checkbox("Word", &u.findOpts.wholeWord);
    ImGui::SameLine(); ImGui::TextDisabled(u.findText.empty() ? "" : "%d match(es)", (int)hits.size());
    ImGui::SameLine(); if (ImGui::SmallButton("x")) u.showFind = false;
}

void DrawProblems(EditorApp& app) {
    auto& u = app.scriptUI;
    int errs = 0, warns = 0;
    for (auto& d : u.diagnostics) (d.error ? errs : warns)++;
    char title[96]; std::snprintf(title, sizeof title, "Problems (%d errors, %d warnings)###probs", errs, warns);
    if (!ImGui::CollapsingHeader(title, ImGuiTreeNodeFlags_DefaultOpen)) return;
    ImGui::BeginChild("##problist", ImVec2(0, 80), true);
    if (u.diagnostics.empty()) ImGui::TextDisabled("No problems.");
    for (size_t i = 0; i < u.diagnostics.size(); ++i) {
        const auto& d = u.diagnostics[i];
        char b[256]; std::snprintf(b, sizeof b, "%s  line %d: %s##d%zu", d.error ? "[error]" : "[warn] ", d.line + 1, d.message.c_str(), i);
        ImGui::PushStyleColor(ImGuiCol_Text, d.error ? ImVec4(1, .45f, .4f, 1) : ImVec4(.95f, .8f, .4f, 1));
        if (ImGui::Selectable(b)) { if (d.line >= 0) JumpToLine(app, d.line); }
        ImGui::PopStyleColor();
    }
    ImGui::EndChild();
    if (!u.refLines.empty()) {
        ImGui::Text("References to '%s' (%d lines)", u.refName.c_str(), (int)u.refLines.size());
        ImGui::SameLine(); if (ImGui::SmallButton("Clear##refs")) u.refLines.clear();
        ImGui::BeginChild("##reflist", ImVec2(0, 60), true);
        for (int l : u.refLines) {
            std::string t = l < (int)u.lines.size() ? u.lines[l] : "";
            size_t a = t.find_first_not_of(" \t"); t = a == std::string::npos ? "" : t.substr(a);
            char b[256]; std::snprintf(b, sizeof b, "%d: %s##r%d", l + 1, t.c_str(), l);
            if (ImGui::Selectable(b)) JumpToLine(app, l);
        }
        ImGui::EndChild();
    }
}

void PushDebugState(EditorApp& app) {
    auto& u = app.scriptUI;
    SyncActive(app);
    std::vector<std::pair<std::string, int>> bps;
    for (int i = 0; i < (int)u.tabs.size(); ++i) {
        const auto& t = u.tabs[i];
        std::string rel = AssetManager::Get().MakeRelative(t.path);
        for (int l : t.breakpoints) { bps.push_back({t.path, l + 1}); if (!rel.empty() && rel != t.path) bps.push_back({rel, l + 1}); }
    }
    auto& sc = app.runtime.Scripts();
    sc.SetBreakpoints(bps);
    sc.SetWatches(u.watches);
}

void PollBreakHit(EditorApp& app) {
    auto& u = app.scriptUI;
    PushDebugState(app);
    ScriptSystem::BreakHit h;
    if (app.runtime.Scripts().TakeBreakHit(h)) {
        u.hit = h; u.hasHit = true;
        if (app.play == PlayState::Playing) app.Pause();    // takes effect after the current frame
        app.showScriptEditor = true;
        for (int i = 0; i < (int)u.tabs.size(); ++i) {
            if (SamePath(h.script, u.tabs[i].path) || SamePath(h.script, AssetManager::Get().MakeRelative(u.tabs[i].path))) {
                if (i != u.active) Activate(app, i);
                JumpToLine(app, std::max(0, h.line - 1));
                break;
            }
        }
    }
    if (app.play == PlayState::Edit) u.hasHit = false;
}

void DrawDebugPanel(EditorApp& app) {
    auto& u = app.scriptUI;
    std::string hdr = u.hasHit ? "Debugger - paused at line " + std::to_string(u.hit.line) + "###dbg" : "Debugger###dbg";
    if (!ImGui::CollapsingHeader(hdr.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) return;
    if (!u.hasHit) ImGui::TextDisabled("Click the gutter to set a breakpoint, then press Play. Execution pauses after the frame that hits it.");
    ImGui::BeginChild("##dbgwatch", ImVec2(0, 90), true);
    ImGui::SetNextItemWidth(160);
    bool add = ImGui::InputTextWithHint("##nw", "watch expression", &u.newWatch, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine(); if ((ImGui::Button("Add watch") || add) && !u.newWatch.empty()) { u.watches.push_back(u.newWatch); u.newWatch.clear(); }
    int rm = -1;
    for (int i = 0; i < (int)u.watches.size(); ++i) {
        std::string val = "-";
        if (u.hasHit) for (auto& w : u.hit.watches) if (w.first == u.watches[i]) val = w.second;
        ImGui::PushID(i);
        if (ImGui::SmallButton("x")) rm = i;
        ImGui::SameLine(); ImGui::Text("%s = %s", u.watches[i].c_str(), val.c_str());
        ImGui::PopID();
    }
    if (rm >= 0) u.watches.erase(u.watches.begin() + rm);
    ImGui::EndChild();
    if (u.hasHit) {
        ImGui::Text("Locals");
        ImGui::BeginChild("##dbglocals", ImVec2(0, 70), true);
        for (auto& l : u.hit.locals) ImGui::Text("%s = %s", l.first.c_str(), l.second.c_str());
        ImGui::EndChild();
        ImGui::Text("Call stack");
        ImGui::BeginChild("##dbgstack", ImVec2(0, 70), true);
        for (size_t i = 0; i < u.hit.stack.size(); ++i) {
            const auto& f = u.hit.stack[i];
            ImGui::Text("#%d %s  %s:%d", (int)i, f.func.empty() ? "(main chunk)" : f.func.c_str(), f.script.c_str(), f.line);
        }
        ImGui::EndChild();
        if (ImGui::Button("Resume") && app.play == PlayState::Paused) { u.hasHit = false; app.Play(); }
    }
    if (!Exceptions().All().empty()) {
        ImGui::Text("Runtime exceptions (%d)", (int)Exceptions().All().size());
        ImGui::SameLine(); if (ImGui::SmallButton("Clear##exc")) Exceptions().Clear();
        ImGui::BeginChild("##dbgexc", ImVec2(0, 90), true);
        for (auto it = Exceptions().All().rbegin(); it != Exceptions().All().rend(); ++it) {
            std::string head = it->source + ": " + it->message + (it->count > 1 ? "  (x" + std::to_string(it->count) + ")" : "");
            if (ImGui::TreeNode(head.c_str())) { ImGui::TextUnformatted(it->traceback.c_str()); ImGui::TreePop(); }
        }
        ImGui::EndChild();
    }
    int total = 0; for (auto& t : u.tabs) total += (int)t.breakpoints.size();
    ImGui::TextDisabled("%d breakpoint(s) across %d tab(s)", total, (int)u.tabs.size());
    ImGui::SameLine(); if (ImGui::SmallButton("Clear all")) { u.breakpoints.clear(); for (auto& t : u.tabs) t.breakpoints.clear(); }
}

} // namespace scriptui
} // namespace strata
