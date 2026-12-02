// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Built-in script editor: tabs, syntax highlighting, line gutter with breakpoints,
// autocomplete, folding navigation, formatting, snippets and templates.
#include "Editor/ScriptEditorUI.h"
#include "Core/Log.h"
#include "Assets/AssetManager.h"
#include "Scripting/GDScript.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

namespace strata {

namespace scriptui {

bool IsGd(const std::string& path) { std::string e = fs::Extension(path); return e == "gd" || e == "gds"; }

void SyncActive(EditorApp& app) {
    auto& u = app.scriptUI;
    if (u.active < 0 || u.active >= (int)u.tabs.size()) return;
    auto& t = u.tabs[u.active];
    t.path = app.scriptEditorPath; t.text = app.scriptEditorText; t.dirty = app.scriptEditorDirty;
    t.breakpoints = u.breakpoints;
}

void Activate(EditorApp& app, int index) {
    auto& u = app.scriptUI;
    if (index < 0 || index >= (int)u.tabs.size() || index == u.active) return;
    SyncActive(app);
    u.active = index;
    const auto& t = u.tabs[index];
    app.scriptEditorPath = t.path; app.scriptEditorText = t.text; app.scriptEditorDirty = t.dirty;
    u.breakpoints = t.breakpoints;
    u.cacheValid = false; u.acOpen = false; u.refLines.clear(); app.scriptEditorStatus.clear();
}

void CloseTab(EditorApp& app, int index) {
    auto& u = app.scriptUI;
    if (index < 0 || index >= (int)u.tabs.size()) return;
    SyncActive(app);
    u.tabs.erase(u.tabs.begin() + index);
    if (u.tabs.empty()) {
        u.active = -1; app.scriptEditorPath.clear(); app.scriptEditorText.clear();
        app.scriptEditorDirty = false; u.breakpoints.clear(); u.cacheValid = false;
        return;
    }
    int next = std::min(index, (int)u.tabs.size() - 1);
    u.active = -1;                       // force Activate to load
    Activate(app, next);
}

void Rebuild(EditorApp& app) {
    auto& u = app.scriptUI;
    const std::string& s = app.scriptEditorText;
    if (u.cacheValid && u.cachedText == s) return;
    u.cachedText = s; u.cacheValid = true;
    u.lines.clear(); u.lineRuns.clear();
    for (size_t p = 0;;) {
        size_t e = s.find('\n', p);
        u.lines.push_back(s.substr(p, e == std::string::npos ? std::string::npos : e - p));
        if (e == std::string::npos) break;
        p = e + 1;
    }
    u.lineRuns.assign(u.lines.size(), {});
    std::vector<int> lineStart(u.lines.size(), 0);
    for (size_t i = 1, off = 0; i < u.lines.size(); ++i) { off += u.lines[i - 1].size() + 1; lineStart[i] = (int)off; }
    const bool gd = IsGd(app.scriptEditorPath);
    if (!gd) {
        for (const auto& t : TokenizeLua(s)) {
            int a = t.start, b = t.start + t.len;
            int l = LineOfOffset(s, a);
            while (a < b && l < (int)u.lines.size()) {
                int ls = lineStart[l], le = ls + (int)u.lines[l].size();
                int segEnd = std::min(b, le);
                if (segEnd > a) u.lineRuns[l].push_back({a - ls, segEnd - a, t.kind});
                a = le + 1; ++l;
            }
        }
        u.folds = FindFoldRegions(s);
    } else {
        u.folds.clear();
    }
    u.diagnostics.clear();
    if (gd) {
        std::string err; GDScriptToLua(s, &err);
        if (!err.empty()) {
            Diagnostic d = ParseLuaError(":" + err); d.error = true;
            if (d.line < 0) { d.line = 0; d.message = err; }
            u.diagnostics.push_back(d);
        }
    } else {
        std::vector<uint8_t> bytes; std::string err;
        if (!CompileScriptBytecode("script", s, false, bytes, &err)) {
            Diagnostic d = ParseLuaError(err); d.error = true;
            if (d.line < 0) d.line = 0;
            u.diagnostics.push_back(d);
        }
        for (auto& w : LintLua(s)) {
            bool dup = false;
            for (auto& d : u.diagnostics) dup = dup || (d.line == w.line && d.error);
            if (!dup) u.diagnostics.push_back(w);
        }
    }
}

void JumpToLine(EditorApp& app, int line) {
    auto& u = app.scriptUI;
    Rebuild(app);
    line = std::max(0, std::min(line, (int)u.lines.size() - 1));
    int off = 0;
    for (int i = 0; i < line; ++i) off += (int)u.lines[i].size() + 1;
    u.jumpOffset = off; u.jumpSelectLen = (int)u.lines[line].size();
}

} // namespace scriptui

using namespace scriptui;

namespace {

struct CbCtx { EditorApp* app; bool typed = false, force = false, edited = false; };

int TextCallback(ImGuiInputTextCallbackData* d) {
    auto* c = (CbCtx*)d->UserData; auto& u = c->app->scriptUI;
    if (u.jumpOffset >= 0) {
        d->CursorPos = std::min(u.jumpOffset, d->BufTextLen);
        d->SelectionStart = d->CursorPos;
        d->SelectionEnd = std::min(d->CursorPos + u.jumpSelectLen, d->BufTextLen);
        u.jumpOffset = -1;
    }
    if (u.acInsertIndex >= 0 && u.acInsertIndex < (int)u.acResult.items.size()) {
        const auto& it = u.acResult.items[u.acInsertIndex];
        int a = std::min(u.acResult.replaceStart, d->CursorPos);
        d->DeleteChars(a, d->CursorPos - a);
        d->InsertChars(a, it.insert.c_str());
        u.acInsertIndex = -1; u.acOpen = false; c->edited = true;
    } else if (c->typed || c->force) {
        u.acResult = CompleteLua(std::string(d->Buf, d->BufTextLen), d->CursorPos);
        u.acOpen = !u.acResult.items.empty(); u.acSel = 0;
    } else if (d->CursorPos != u.lastCursor) {
        u.acOpen = false;
    }
    u.lastCursor = d->CursorPos;
    return 0;
}

ImU32 KindColor(TokKind k) {
    switch (k) {
        case TokKind::Keyword: return IM_COL32(86, 156, 214, 255);
        case TokKind::String:  return IM_COL32(206, 145, 120, 255);
        case TokKind::Number:  return IM_COL32(181, 206, 168, 255);
        case TokKind::Comment: return IM_COL32(106, 153, 85, 255);
        case TokKind::Api:     return IM_COL32(78, 201, 176, 255);
        case TokKind::Punct:   return IM_COL32(190, 190, 190, 255);
        default:               return IM_COL32(220, 220, 220, 255);
    }
}

float TextW(const std::string& s, int from, int len) {
    return ImGui::CalcTextSize(s.c_str() + from, s.c_str() + from + len).x;
}

// Colored text for visible lines, drawn under the (transparent-text) input widget.
void DrawHighlight(EditorApp& app, ImVec2 textOrigin, float scrollY, float lineH, ImVec2 clipMin, ImVec2 clipMax) {
    auto& u = app.scriptUI; ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(clipMin, clipMax, true);
    int first = std::max(0, (int)(scrollY / lineH)), last = std::min((int)u.lines.size() - 1, first + (int)((clipMax.y - clipMin.y) / lineH) + 2);
    for (int i = first; i <= last; ++i) {
        float y = textOrigin.y - scrollY + i * lineH; const std::string& ln = u.lines[i];
        int pos = 0;
        auto put = [&](int a, int len, ImU32 col) { if (len > 0) dl->AddText(ImVec2(textOrigin.x + TextW(ln, 0, a), y), col, ln.c_str() + a, ln.c_str() + a + len); };
        for (const auto& r : u.lineRuns[i]) {
            if (r.col > pos) put(pos, r.col - pos, KindColor(TokKind::Ident));
            put(r.col, r.len, KindColor(r.kind)); pos = r.col + r.len;
        }
        if (pos < (int)ln.size()) put(pos, (int)ln.size() - pos, KindColor(TokKind::Ident));
        for (const auto& dg : u.diagnostics) if (dg.line == i) {
            ImU32 col = dg.error ? IM_COL32(240, 80, 70, 255) : IM_COL32(230, 180, 60, 255);
            float w = std::max(TextW(ln, 0, (int)ln.size()), 12.0f);
            dl->AddLine(ImVec2(textOrigin.x, y + lineH - 1), ImVec2(textOrigin.x + w, y + lineH - 1), col, 1.5f);
        }
    }
    dl->PopClipRect();
}

void DrawGutterAndCaret(EditorApp& app, ImVec2 origin, float gutterW, ImVec2 rmin, ImVec2 rmax, float scrollY,
                        float lineH, bool active, ImVec2 textOrigin) {
    auto& u = app.scriptUI; ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 gmin(origin.x, rmin.y), gmax(origin.x + gutterW, rmax.y);
    dl->AddRectFilled(gmin, gmax, IM_COL32(30, 30, 34, 255));
    dl->PushClipRect(gmin, gmax, true);
    const int n = (int)u.lines.size();
    int first = std::max(0, (int)(scrollY / lineH)), last = std::min(n - 1, first + (int)((rmax.y - rmin.y) / lineH) + 2);
    const bool hitHere = u.hasHit && HitIsActive(app);
    ImVec2 mouse = ImGui::GetIO().MousePos;
    bool clicked = ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered() && mouse.x >= gmin.x && mouse.x < gmax.x && mouse.y >= gmin.y && mouse.y < gmax.y;
    int clickLine = clicked ? (int)((mouse.y - textOrigin.y + scrollY) / lineH) : -1;
    for (int i = first; i <= last; ++i) {
        float y = textOrigin.y - scrollY + i * lineH; char b[16]; std::snprintf(b, sizeof b, "%d", i + 1);
        if (hitHere && u.hit.line - 1 == i) dl->AddRectFilled(ImVec2(gmin.x, y), ImVec2(rmax.x, y + lineH), IM_COL32(220, 190, 40, 60));
        dl->AddText(ImVec2(gmax.x - 18 - ImGui::CalcTextSize(b).x, y), IM_COL32(130, 130, 140, 255), b);
        if (u.breakpoints.count(i)) dl->AddCircleFilled(ImVec2(gmin.x + 9, y + lineH * 0.5f), lineH * 0.32f, IM_COL32(225, 60, 60, 255));
        for (const auto& dg : u.diagnostics) if (dg.line == i && !u.breakpoints.count(i))
            dl->AddCircleFilled(ImVec2(gmin.x + 9, y + lineH * 0.5f), 3.0f, dg.error ? IM_COL32(240, 80, 70, 255) : IM_COL32(230, 180, 60, 255));
        for (const auto& f : u.folds) if (f.startLine == i) {
            float cx = gmax.x - 9, cy = y + lineH * 0.5f;
            dl->AddTriangleFilled(ImVec2(cx - 3, cy - 4), ImVec2(cx - 3, cy + 4), ImVec2(cx + 3, cy), IM_COL32(150, 150, 160, 255));
        }
    }
    dl->PopClipRect();
    if (clicked && clickLine >= 0 && clickLine < n) {
        bool onFold = mouse.x > gmax.x - 18; int foldEnd = -1;
        for (const auto& f : u.folds) if (f.startLine == clickLine) foldEnd = f.endLine;
        if (onFold && foldEnd >= 0) JumpToLine(app, foldEnd);       // ImGui text boxes can't collapse text: jump to the block end
        else { if (!u.breakpoints.erase(clickLine)) u.breakpoints.insert(clickLine); }
    }
    if (ImGui::IsMouseHoveringRect(gmin, gmax))
        ImGui::SetTooltip("Click: toggle breakpoint\nTriangle: jump to end of block");
    if (active && std::fmod(ImGui::GetTime(), 1.0) < 0.6) {
        int off = std::min(u.lastCursor, (int)app.scriptEditorText.size());
        int ln = LineOfOffset(app.scriptEditorText, off), ls = off;
        while (ls > 0 && app.scriptEditorText[ls - 1] != '\n') --ls;
        if (ln < n) {
            float x = textOrigin.x + TextW(u.lines[ln], 0, std::min(off - ls, (int)u.lines[ln].size()));
            float y = textOrigin.y - scrollY + ln * lineH;
            dl->PushClipRect(rmin, rmax, true);
            dl->AddLine(ImVec2(x, y), ImVec2(x, y + lineH), IM_COL32(235, 235, 235, 255), 1.0f);
            dl->PopClipRect();
        }
    }
}

void DrawCompletionPopup(EditorApp& app, ImVec2 textOrigin, float scrollY, float lineH) {
    auto& u = app.scriptUI;
    int off = std::min(u.lastCursor, (int)app.scriptEditorText.size());
    int ln = LineOfOffset(app.scriptEditorText, off), ls = off;
    while (ls > 0 && app.scriptEditorText[ls - 1] != '\n') --ls;
    if (ln >= (int)u.lines.size()) return;
    ImVec2 pos(textOrigin.x + TextW(u.lines[ln], 0, std::min(off - ls, (int)u.lines[ln].size())),
               textOrigin.y - scrollY + (ln + 1) * lineH);
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSizeConstraints(ImVec2(260, 0), ImVec2(520, 220));
    ImGuiWindowFlags f = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
    if (ImGui::Begin("##autocomplete", nullptr, f)) {
        const int n = std::min((int)u.acResult.items.size(), 12);
        for (int i = 0; i < n; ++i) {
            const auto& it = u.acResult.items[i];
            if (ImGui::Selectable((it.label + "   " + it.detail).c_str(), i == u.acSel)) u.acInsertIndex = i;
            if (i == u.acSel && ImGui::IsWindowAppearing()) ImGui::SetScrollHereY();
        }
    }
    ImGui::End();
}

} // namespace

void EditorApp::OpenScriptEditor(const fs::Path& path) {
    if (!fs::IsFile(path)) {
        STRATA_ERROR("Cannot edit missing script '{}'", path.string());
        return;
    }
    showScriptEditor = true;
    SyncActive(*this);
    const std::string p = path.string();
    for (int i = 0; i < (int)scriptUI.tabs.size(); ++i)
        if (scriptUI.tabs[i].path == p) { Activate(*this, i); return; }
    ScriptTabData t; t.path = p; t.text = fs::ReadText(path);
    scriptUI.tabs.push_back(std::move(t));
    scriptUI.active = -1;
    Activate(*this, (int)scriptUI.tabs.size() - 1);
    scriptEditorStatus.clear();
}

bool EditorApp::AnyScriptDirty() const {
    if (scriptEditorDirty) return true;
    for (int i = 0; i < (int)scriptUI.tabs.size(); ++i)
        if (i != scriptUI.active && scriptUI.tabs[i].dirty) return true;
    return false;
}

namespace {
// Pushes a just-saved script into the running game. Only while playing/paused; a no-op in Edit mode.
void HotReload(EditorApp& app, const std::string& path) {
    if (app.play == PlayState::Edit) return;
    std::string rel = AssetManager::Get().MakeRelative(path);
    int n = app.runtime.Scripts().ReloadScript(rel.empty() ? path : rel);
    if (n) app.scriptEditorStatus = "Saved and hot reloaded (" + std::to_string(n) + ").";
}
} // namespace

bool EditorApp::SaveAllScripts() {
    SyncActive(*this);
    bool ok = true;
    for (auto& t : scriptUI.tabs) {
        if (!t.dirty) continue;
        if (fs::WriteText(t.path, t.text)) { t.dirty = false; HotReload(*this, t.path); }
        else { ok = false; STRATA_ERROR("Could not save script '{}'", t.path); }
    }
    if (scriptUI.active >= 0) scriptEditorDirty = scriptUI.tabs[scriptUI.active].dirty;
    return ok;
}

namespace {

void SaveActive(EditorApp& app) {
    if (app.scriptUI.active < 0) return;
    if (fs::WriteText(app.scriptEditorPath, app.scriptEditorText)) {
        app.scriptEditorDirty = false; app.scriptEditorStatus = "Saved.";
        STRATA_INFO("Saved script '{}'", app.scriptEditorPath);
        HotReload(app, app.scriptEditorPath);
    } else app.scriptEditorStatus = "Save failed.";
}

void DrawScriptToolbar(EditorApp& app) {
    auto& u = app.scriptUI;
    if (ImGui::Button("Save")) SaveActive(app);
    ImGui::SameLine(); if (ImGui::Button("Save All")) { app.SaveAllScripts(); app.scriptEditorStatus = "Saved all."; }
    ImGui::SameLine();
    if (ImGui::Button("Reload")) {
        app.scriptEditorText = fs::ReadText(fs::Path(app.scriptEditorPath)); app.scriptEditorDirty = false;
        app.scriptEditorStatus = "Reloaded from disk.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Format") && !IsGd(app.scriptEditorPath)) {
        app.scriptEditorText = FormatLua(app.scriptEditorText); app.scriptEditorDirty = true;
    }
    ImGui::SameLine(); if (ImGui::Button("Find")) { u.showFind = true; u.focusFind = true; }
    ImGui::SameLine();
    if (ImGui::Button("Snippets")) ImGui::OpenPopup("##snips");
    if (ImGui::BeginPopup("##snips")) {
        for (const auto& sn : LuaSnippets())
            if (ImGui::Selectable((std::string(sn.trigger) + "  -  " + sn.description).c_str())) {
                app.scriptEditorText += std::string(app.scriptEditorText.empty() || app.scriptEditorText.back() == '\n' ? "" : "\n") + sn.body + "\n";
                app.scriptEditorDirty = true;
            }
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Template")) ImGui::OpenPopup("##tmpl");
    if (ImGui::BeginPopup("##tmpl")) {
        for (const auto& t : LuaTemplates())
            if (ImGui::Selectable(t.title)) { app.scriptEditorText = t.body; app.scriptEditorDirty = true; }
        ImGui::EndPopup();
    }
    ImGui::SameLine(); ImGui::Checkbox("Panels", &u.showPanels);
}

} // namespace

namespace {

// Gutter + highlighted editor + autocomplete popup.
void DrawEditorBody(EditorApp& app, bool force) {
    auto& u = app.scriptUI; ImGuiIO& io = ImGui::GetIO();
    const float lineH = ImGui::GetTextLineHeight();
    const float gutterW = ImGui::CalcTextSize("00000").x + 30.0f;
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float h = std::max(80.0f, avail.y - ImGui::GetTextLineHeightWithSpacing() - (u.showPanels ? 190.0f : 0.0f));
    ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(ImVec2(origin.x + gutterW, origin.y));
    ImGuiID id = ImGui::GetID("##code");
    const bool active = ImGui::GetActiveID() == id;

    if (active && u.acOpen && !u.acResult.items.empty()) {   // popup keys win over the text box
        const int n = (int)u.acResult.items.size();
        ImGuiID owner = ImGui::GetID("##acown");
        auto take = [&](ImGuiKey k) { if (!ImGui::IsKeyPressed(k, true)) return false; ImGui::SetKeyOwner(k, owner, ImGuiInputFlags_LockThisFrame); return true; };
        if (take(ImGuiKey_DownArrow)) u.acSel = std::min(u.acSel + 1, n - 1);
        if (take(ImGuiKey_UpArrow)) u.acSel = std::max(u.acSel - 1, 0);
        if (take(ImGuiKey_Enter) || take(ImGuiKey_KeypadEnter) || take(ImGuiKey_Tab)) u.acInsertIndex = u.acSel;
        if (take(ImGuiKey_Escape)) u.acOpen = false;
    }
    int jumpLine = u.jumpOffset >= 0 ? LineOfOffset(app.scriptEditorText, u.jumpOffset) : -1;
    if (u.jumpOffset >= 0 || u.acInsertIndex >= 0) ImGui::SetKeyboardFocusHere();

    CbCtx ctx{&app};
    ctx.typed = active && (!io.InputQueueCharacters.empty() || ImGui::IsKeyPressed(ImGuiKey_Backspace));
    ctx.force = force && active;
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 0, 0, 0));
    bool changed = ImGui::InputTextMultiline("##code", &app.scriptEditorText, ImVec2(avail.x - gutterW, h),
                                             ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_CallbackAlways, TextCallback, &ctx);
    ImGui::PopStyleColor(2);
    if (changed || ctx.edited) { app.scriptEditorDirty = true; u.acInsertIndex = -1; }
    ImVec2 rmin = ImGui::GetItemRectMin(), rmax = ImGui::GetItemRectMax();
    ImGuiWindow* child = ImGui::FindWindowByName((std::string(ImGui::GetCurrentWindow()->Name) + "/##code_" +
                         [&] { char b[16]; std::snprintf(b, sizeof b, "%08X", id); return std::string(b); }()).c_str());
    float scrollY = child ? child->Scroll.y : 0.0f;
    if (child && jumpLine >= 0) { scrollY = std::max(0.0f, jumpLine * lineH - h / 3); ImGui::SetScrollY(child, scrollY); }
    ImGuiInputTextState* st = ImGui::GetInputTextState(id);
    float scrollX = st ? st->Scroll.x : 0.0f;
    Rebuild(app);
    ImVec2 textOrigin(rmin.x + ImGui::GetStyle().FramePadding.x - scrollX, rmin.y + ImGui::GetStyle().FramePadding.y);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    DrawHighlight(app, textOrigin, scrollY, lineH, rmin, rmax);
    DrawGutterAndCaret(app, origin, gutterW, rmin, rmax, scrollY, lineH, active, textOrigin);
    if (u.acOpen && active && !u.acResult.items.empty()) DrawCompletionPopup(app, textOrigin, scrollY, lineH);
    (void)dl;
}

} // namespace

void EditorApp::DrawScriptEditor() {
    if (!showScriptEditor) return;
    auto& u = scriptUI;
    PollBreakHit(*this);
    ImGui::SetNextWindowSize(ImVec2(820, 640), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Script Editor", &showScriptEditor)) { ImGui::End(); return; }
    if (u.active < 0) {
        ImGui::TextDisabled("No script open. Double-click a script in the Project Browser, or attach one in the Inspector.");
        ImGui::End(); return;
    }
    // Tab bar
    int toClose = -1, toActivate = -1;
    if (ImGui::BeginTabBar("##scripttabs", ImGuiTabBarFlags_AutoSelectNewTabs | ImGuiTabBarFlags_FittingPolicyScroll)) {
        for (int i = 0; i < (int)u.tabs.size(); ++i) {
            bool isActive = i == u.active, open = true;
            bool dirty = isActive ? scriptEditorDirty : u.tabs[i].dirty;
            std::string name = fs::Path(u.tabs[i].path).filename().string() + (dirty ? " *" : "") + "###tab" + u.tabs[i].path;
            if (ImGui::BeginTabItem(name.c_str(), &open, dirty ? ImGuiTabItemFlags_UnsavedDocument : 0)) {
                if (!isActive) toActivate = i;
                ImGui::EndTabItem();
            }
            if (!open) toClose = i;
        }
        ImGui::EndTabBar();
    }
    if (toClose >= 0) { CloseTab(*this, toClose); ImGui::End(); return; }
    if (toActivate >= 0) Activate(*this, toActivate);
    ImGui::TextDisabled("%s", scriptEditorPath.c_str());
    DrawScriptToolbar(*this);
    DrawFindBar(*this);
    Rebuild(*this);

    // Shortcuts (window focused)
    ImGuiIO& io = ImGui::GetIO();
    bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    if (focused && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) SaveActive(*this);
    if (focused && io.KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_F, false) || ImGui::IsKeyPressed(ImGuiKey_H, false))) { u.showFind = true; u.focusFind = true; }
    bool force = focused && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Space, false);
    if (focused && ImGui::IsKeyPressed(ImGuiKey_F12, false)) {
        std::string w = WordAt(scriptEditorText, u.lastCursor);
        if (io.KeyShift) { u.refName = w; u.refLines = FindReferenceLines(scriptEditorText, w); u.showPanels = true; }
        else { int l = FindDefinitionLine(scriptEditorText, w); if (l >= 0) JumpToLine(*this, l); else scriptEditorStatus = "No definition found for '" + w + "'."; }
    }
    DrawEditorBody(*this, force);
    if (!scriptEditorStatus.empty()) ImGui::TextDisabled("%s", scriptEditorStatus.c_str());
    if (u.showPanels) { DrawProblems(*this); DrawDebugPanel(*this); }
    ImGui::End();
}

} // namespace strata
