// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// UI Designer: widget palette, hierarchy, inspector, themes, fonts, animations, event
// binding and a live preview. Logic lives in UI/UITools; drawing in UI/UIDraw.
#include "Editor/EditorApp.h"
#include "UI/UIDraw.h"
#include "UI/UITools.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace strata {

namespace {

const UIKind kKinds[] = {UIKind::Panel, UIKind::Container, UIKind::Button, UIKind::Text, UIKind::Image,
                         UIKind::ScrollView, UIKind::InputField, UIKind::Slider, UIKind::Checkbox,
                         UIKind::Dropdown, UIKind::ProgressBar, UIKind::List};

struct UiDesigner {
    UIDocument doc;
    UIRuntime rt;
    std::string path = "Assets/UI/Main.strataui", status, sel;
    bool live = false, dirty = false, init = false;
    int resIdx = 0;
    float customW = 1280, customH = 720;
    std::string newAnimTarget;
    std::vector<std::string> problems;
};
UiDesigner g;

struct Res { const char* name; float w, h; };
const Res kRes[] = {{"1920x1080 (landscape)", 1920, 1080}, {"1280x720 (landscape)", 1280, 720},
                    {"1024x768 (4:3)", 1024, 768}, {"800x600", 800, 600},
                    {"390x844 (phone portrait)", 390, 844}, {"Custom", 0, 0}};

void Rebuild() { g.rt.SetDocument(g.doc); g.problems = UIValidate(g.doc); g.dirty = true; }

UIWidget* Sel() { return g.sel.empty() ? nullptr : UIFind(g.doc.root, g.sel); }

void AddWidget(UIKind k) {
    UIWidget* parent = Sel();
    // Containers accept children; leaf widgets add to their parent instead.
    if (parent && (parent->kind == UIKind::Button || parent->kind == UIKind::Text || parent->kind == UIKind::Image ||
                   parent->kind == UIKind::Slider || parent->kind == UIKind::Checkbox || parent->kind == UIKind::InputField ||
                   parent->kind == UIKind::Dropdown || parent->kind == UIKind::ProgressBar || parent->kind == UIKind::List)) {
        UIWidget* pp = UIFindParent(g.doc.root, parent);
        parent = pp ? pp : &g.doc.root;
    }
    if (!parent) parent = &g.doc.root;
    UIWidget w = UINewWidget(k, UIUniqueId(g.doc, UIKindName(k)));
    g.sel = w.id;
    parent->children.push_back(std::move(w));
    Rebuild();
}

void DeleteSel() {
    UIWidget* w = Sel();
    if (!w || w == &g.doc.root) return;
    UIWidget* p = UIFindParent(g.doc.root, w);
    if (!p) return;
    for (size_t i = 0; i < p->children.size(); ++i)
        if (&p->children[i] == w) { p->children.erase(p->children.begin() + i); break; }
    g.sel.clear();
    Rebuild();
}

void MoveSel(int dir) {
    UIWidget* w = Sel();
    UIWidget* p = w ? UIFindParent(g.doc.root, w) : nullptr;
    if (!p) return;
    int i = (int)(w - p->children.data()), j = i + dir;
    if (j < 0 || j >= (int)p->children.size()) return;
    std::swap(p->children[i], p->children[j]);
    Rebuild();
}

void DuplicateSel() {
    UIWidget* w = Sel();
    UIWidget* p = w ? UIFindParent(g.doc.root, w) : nullptr;
    if (!p) return;
    UIWidget c = *w;
    c.id = UIUniqueId(g.doc, w->id);
    // Children keep their ids unless they would collide; re-id them too.
    std::string base = c.id;
    p->children.push_back(std::move(c));
    g.sel = base;
    Rebuild();
}

void DrawTree(UIWidget& w) {
    ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (w.children.empty()) f |= ImGuiTreeNodeFlags_Leaf;
    if (w.id == g.sel) f |= ImGuiTreeNodeFlags_Selected;
    std::string label = w.id + "  [" + UIKindName(w.kind) + "]";
    ImGui::PushID(&w);
    bool open = ImGui::TreeNodeEx(label.c_str(), f);
    if (ImGui::IsItemClicked()) g.sel = w.id;
    if (open) { for (auto& c : w.children) DrawTree(c); ImGui::TreePop(); }
    ImGui::PopID();
}

bool Color4(const char* label, UIColor& c) {
    float v[4] = {c.r, c.g, c.b, c.a};
    if (ImGui::ColorEdit4(label, v)) { c.r = v[0]; c.g = v[1]; c.b = v[2]; c.a = v[3]; return true; }
    return false;
}

bool Combo(const char* label, int& idx, const char* const* names, int n) {
    bool ch = false;
    if (ImGui::BeginCombo(label, names[std::clamp(idx, 0, n - 1)])) {
        for (int i = 0; i < n; ++i)
            if (ImGui::Selectable(names[i], i == idx)) { idx = i; ch = true; }
        ImGui::EndCombo();
    }
    return ch;
}

} // namespace

namespace {

const char* const kLayouts[] = {"None", "Horizontal", "Vertical", "Grid"};
const char* const kEases[] = {"Linear", "EaseIn", "EaseOut", "EaseInOut"};
const char* const kStyles[] = {"", "primary", "danger", "muted"};
const char* const kProps[] = {"alpha", "x", "y", "scale"};
const char* const kTriggers[] = {"", "show", "hover", "click"};
const char* const kEvents[] = {"click", "change", "submit", "hover"};
const char* const kActions[] = {"emit", "show", "hide", "toggle", "play"};

int IndexOf(const char* const* names, int n, const std::string& s) {
    for (int i = 0; i < n; ++i) if (s == names[i]) return i;
    return 0;
}

bool Text(const char* label, std::string& s) { return ImGui::InputText(label, &s); }
bool Drag(const char* label, float& v, float speed = 1.f, float lo = 0, float hi = 0) {
    return ImGui::DragFloat(label, &v, speed, lo, hi);
}

void InspectRect(UIWidget& w) {
    bool ch = false;
    if (ImGui::CollapsingHeader("Rect & Anchors", ImGuiTreeNodeFlags_DefaultOpen)) {
        ch |= Drag("Anchor Min X", w.anchorMinX, 0.01f, 0, 1); ch |= Drag("Anchor Min Y", w.anchorMinY, 0.01f, 0, 1);
        ch |= Drag("Anchor Max X", w.anchorMaxX, 0.01f, 0, 1); ch |= Drag("Anchor Max Y", w.anchorMaxY, 0.01f, 0, 1);
        if (ImGui::Button("Center")) { w.anchorMinX = w.anchorMaxX = w.anchorMinY = w.anchorMaxY = 0.5f; ch = true; }
        ImGui::SameLine();
        if (ImGui::Button("Stretch")) { w.anchorMinX = w.anchorMinY = 0; w.anchorMaxX = w.anchorMaxY = 1; w.posX = w.posY = w.sizeX = w.sizeY = 0; ch = true; }
        ImGui::SameLine();
        if (ImGui::Button("Top Left")) { w.anchorMinX = w.anchorMaxX = w.anchorMinY = w.anchorMaxY = 0; w.pivotX = w.pivotY = 0; ch = true; }
        ImGui::SameLine();
        if (ImGui::Button("Top Right")) { w.anchorMinX = w.anchorMaxX = 1; w.anchorMinY = w.anchorMaxY = 0; w.pivotX = 1; w.pivotY = 0; ch = true; }
        ch |= Drag("Pos X", w.posX); ch |= Drag("Pos Y", w.posY);
        ch |= Drag("Size X", w.sizeX); ch |= Drag("Size Y", w.sizeY);
        ch |= Drag("Pivot X", w.pivotX, 0.01f, 0, 1); ch |= Drag("Pivot Y", w.pivotY, 0.01f, 0, 1);
        ch |= ImGui::Checkbox("Visible", &w.visible); ImGui::SameLine();
        ch |= ImGui::Checkbox("Interactable", &w.interactable);
        ch |= Drag("Preferred W", w.prefW); ch |= Drag("Preferred H", w.prefH);
        ch |= Drag("Flex", w.flex, 0.05f, 0, 20);
    }
    if (ch) Rebuild();
}

void InspectLayout(UIWidget& w) {
    if (!ImGui::CollapsingHeader("Layout Group")) return;
    bool ch = false;
    int l = (int)w.layout;
    if (Combo("Layout", l, kLayouts, 4)) { w.layout = (UILayout)l; ch = true; }
    if (w.layout != UILayout::None) {
        ch |= Drag("Spacing", w.spacing); ch |= Drag("Padding", w.padding);
        ch |= ImGui::SliderInt("Child Align", &w.childAlign, 0, 2);
    }
    if (w.layout == UILayout::Grid) {
        ch |= ImGui::SliderInt("Columns", &w.columns, 1, 12);
        ch |= Drag("Cell W", w.cellW); ch |= Drag("Cell H", w.cellH);
    }
    if (ch) Rebuild();
}

void InspectContent(UIWidget& w) {
    if (!ImGui::CollapsingHeader("Content & Style", ImGuiTreeNodeFlags_DefaultOpen)) return;
    bool ch = false;
    ch |= Text("Text", w.text);
    if (w.kind == UIKind::InputField) ch |= Text("Placeholder", w.placeholder);
    if (w.kind == UIKind::Image) ch |= Text("Image Path", w.image);
    // Font: pick from the document's font list.
    if (ImGui::BeginCombo("Font", w.font.empty() ? "(default)" : w.font.c_str())) {
        if (ImGui::Selectable("(default)", w.font.empty())) { w.font.clear(); ch = true; }
        for (auto& f : g.doc.fonts) if (ImGui::Selectable(f.name.c_str(), w.font == f.name)) { w.font = f.name; ch = true; }
        ImGui::EndCombo();
    }
    ch |= Drag("Font Size", w.fontSize, 0.5f, 6, 128);
    static const char* const aligns[] = {"Left", "Center", "Right"};
    ch |= Combo("Text Align", w.textAlign, aligns, 3);
    int st = IndexOf(kStyles, 4, w.style);
    if (Combo("Style", st, kStyles, 4)) { w.style = kStyles[st]; ch = true; }
    if (ImGui::Checkbox("Override Color", &w.hasColor)) ch = true;
    if (w.hasColor) ch |= Color4("Color", w.color);
    if (ImGui::Checkbox("Override Text Color", &w.hasTextColor)) ch = true;
    if (w.hasTextColor) ch |= Color4("Text Color", w.textColor);
    switch (w.kind) {
    case UIKind::Slider: case UIKind::ProgressBar:
        ch |= Drag("Value", w.value, 0.01f); ch |= Drag("Min", w.minValue, 0.01f); ch |= Drag("Max", w.maxValue, 0.01f); break;
    case UIKind::Checkbox: ch |= ImGui::Checkbox("Checked", &w.checked); break;
    case UIKind::ScrollView: ch |= Drag("Content Height", w.contentHeight); break;
    default: break;
    }
    if (w.kind == UIKind::List || w.kind == UIKind::Dropdown) {
        ch |= ImGui::InputInt("Selected", &w.selected);
        if (w.kind == UIKind::List) ch |= Drag("Row Height", w.rowHeight);
        ImGui::TextUnformatted("Items");
        for (size_t i = 0; i < w.items.size(); ++i) {
            ImGui::PushID((int)i);
            ch |= ImGui::InputText("##it", &w.items[i]);
            ImGui::SameLine();
            if (ImGui::SmallButton("x")) { w.items.erase(w.items.begin() + i); ch = true; ImGui::PopID(); break; }
            ImGui::PopID();
        }
        if (ImGui::SmallButton("+ Item")) { w.items.push_back("Item " + std::to_string(w.items.size() + 1)); ch = true; }
    }
    if (ch) Rebuild();
}

void InspectEvents(UIWidget& w) {
    if (!ImGui::CollapsingHeader("Event Binding")) return;
    bool ch = false;
    for (size_t i = 0; i < w.events.size(); ++i) {
        ImGui::PushID((int)i);
        auto& e = w.events[i];
        int ev = IndexOf(kEvents, 4, e.event), ac = IndexOf(kActions, 5, e.action);
        ImGui::SetNextItemWidth(90); if (Combo("##ev", ev, kEvents, 4)) { e.event = kEvents[ev]; ch = true; }
        ImGui::SameLine(); ImGui::SetNextItemWidth(90); if (Combo("##ac", ac, kActions, 5)) { e.action = kActions[ac]; ch = true; }
        ImGui::SameLine(); ImGui::SetNextItemWidth(140); ch |= ImGui::InputText("##tg", &e.target);
        ImGui::SameLine();
        if (ImGui::SmallButton("x")) { w.events.erase(w.events.begin() + i); ch = true; ImGui::PopID(); break; }
        ImGui::PopID();
    }
    if (ImGui::SmallButton("+ Binding")) { w.events.push_back({}); ch = true; }
    ImGui::TextDisabled("emit -> Lua Events.on(target, fn(widgetId, value, text)); target = widget id / animation name.");
    if (ch) Rebuild();
}

void InspectBreakpoints(UIWidget& w) {
    if (!ImGui::CollapsingHeader("Responsive Breakpoints")) return;
    bool ch = false;
    for (size_t i = 0; i < w.breakpoints.size(); ++i) {
        ImGui::PushID((int)i);
        auto& b = w.breakpoints[i];
        ch |= Drag("When width <=", b.maxWidth, 1, 100, 4000);
        ch |= ImGui::Checkbox("Visible", &b.setVisible); if (b.setVisible) { ImGui::SameLine(); ch |= ImGui::Checkbox("##v", &b.visible); }
        ch |= ImGui::Checkbox("Layout", &b.setLayout);
        if (b.setLayout) { ImGui::SameLine(); int l = (int)b.layout; if (Combo("##l", l, kLayouts, 4)) { b.layout = (UILayout)l; ch = true; } }
        ch |= ImGui::Checkbox("Columns", &b.setColumns); if (b.setColumns) { ImGui::SameLine(); ch |= ImGui::SliderInt("##c", &b.columns, 1, 12); }
        ch |= ImGui::Checkbox("Font Size", &b.setFontSize); if (b.setFontSize) { ImGui::SameLine(); ch |= Drag("##f", b.fontSize, 0.5f, 6, 128); }
        if (ImGui::SmallButton("Remove breakpoint")) { w.breakpoints.erase(w.breakpoints.begin() + i); ch = true; ImGui::PopID(); break; }
        ImGui::Separator();
        ImGui::PopID();
    }
    if (ImGui::SmallButton("+ Breakpoint")) { w.breakpoints.push_back({}); ch = true; }
    if (ch) Rebuild();
}

void DrawInspector() {
    UIWidget* w = Sel();
    if (!w) { ImGui::TextDisabled("Select a widget in the hierarchy."); return; }
    ImGui::Text("%s", UIKindName(w->kind));
    std::string id = w->id;
    if (ImGui::InputText("Id", &id, ImGuiInputTextFlags_EnterReturnsTrue) && !id.empty() && id != w->id && !UIFind(g.doc.root, id)) {
        w->id = id; g.sel = id; Rebuild();
    }
    if (w->kind == UIKind::Canvas) {
        bool ch = false;
        ch |= Text("Document Name", g.doc.name);
        ch |= Drag("Reference W", g.doc.refW, 1, 100, 8000); ch |= Drag("Reference H", g.doc.refH, 1, 100, 8000);
        ch |= ImGui::Checkbox("Scale With Screen", &g.doc.scaleWithScreen);
        ch |= Drag("Match (0 width .. 1 height)", g.doc.match, 0.01f, 0, 1);
        if (ch) Rebuild();
    } else InspectRect(*w);
    InspectLayout(*w);
    if (w->kind != UIKind::Canvas) InspectContent(*w);
    if (w->kind != UIKind::Canvas) InspectEvents(*w);
    InspectBreakpoints(*w);
}

} // namespace

namespace {

void DrawThemes() {
    bool ch = false;
    if (ImGui::BeginCombo("Active Theme", g.doc.themes.empty() ? "-" : g.doc.themes[std::clamp(g.doc.theme, 0, (int)g.doc.themes.size() - 1)].name.c_str())) {
        for (int i = 0; i < (int)g.doc.themes.size(); ++i)
            if (ImGui::Selectable(g.doc.themes[i].name.c_str(), i == g.doc.theme)) { g.doc.theme = i; ch = true; }
        ImGui::EndCombo();
    }
    if (ImGui::Button("+ Dark")) { g.doc.themes.push_back(UIDefaultTheme("Dark")); g.doc.theme = (int)g.doc.themes.size() - 1; ch = true; }
    ImGui::SameLine();
    if (ImGui::Button("+ Light")) { g.doc.themes.push_back(UIDefaultTheme("Light")); g.doc.theme = (int)g.doc.themes.size() - 1; ch = true; }
    ImGui::SameLine();
    if (g.doc.themes.size() > 1 && ImGui::Button("Delete")) {
        g.doc.themes.erase(g.doc.themes.begin() + g.doc.theme); g.doc.theme = 0; ch = true;
    }
    if (!g.doc.themes.empty()) {
        UITheme& t = g.doc.themes[std::clamp(g.doc.theme, 0, (int)g.doc.themes.size() - 1)];
        ch |= Text("Name", t.name);
        ch |= Drag("Rounding", t.rounding, 0.1f, 0, 40);
        ch |= Drag("Border Size", t.borderSize, 0.1f, 0, 10);
        ImGui::Separator();
        for (auto& kv : t.colors) ch |= Color4(kv.first.c_str(), kv.second);
    }
    if (ch) Rebuild();
}

void DrawFonts() {
    bool ch = false;
    ImGui::TextWrapped("Fonts are named entries widgets reference. Size and bold map onto the renderer's font scale; "
                       "custom TTF loading is not wired into the draw layer yet, so the path is stored for export only.");
    for (size_t i = 0; i < g.doc.fonts.size(); ++i) {
        ImGui::PushID((int)i);
        auto& f = g.doc.fonts[i];
        ch |= Text("Name", f.name); ch |= Text("Path (TTF)", f.path);
        ch |= Drag("Size", f.size, 0.5f, 6, 128); ch |= ImGui::Checkbox("Bold", &f.bold);
        if (ImGui::SmallButton("Remove font")) { g.doc.fonts.erase(g.doc.fonts.begin() + i); ch = true; ImGui::PopID(); break; }
        ImGui::Separator();
        ImGui::PopID();
    }
    if (ImGui::Button("+ Font")) { UIFont f; f.name = "Font" + std::to_string(g.doc.fonts.size() + 1); g.doc.fonts.push_back(f); ch = true; }
    if (ch) Rebuild();
}

void DrawAnimations() {
    bool ch = false;
    for (size_t i = 0; i < g.doc.animations.size(); ++i) {
        ImGui::PushID((int)i);
        auto& a = g.doc.animations[i];
        ch |= Text("Name", a.name);
        // Target widget: free text with the selected widget as a quick fill.
        ch |= Text("Widget", a.widget);
        if (!g.sel.empty()) { ImGui::SameLine(); if (ImGui::SmallButton("use selected")) { a.widget = g.sel; ch = true; } }
        int p = IndexOf(kProps, 4, a.prop);
        if (Combo("Property", p, kProps, 4)) { a.prop = kProps[p]; ch = true; }
        ch |= Drag("From", a.from, 0.01f); ch |= Drag("To", a.to, 0.01f);
        ch |= Drag("Duration", a.duration, 0.01f, 0, 30); ch |= Drag("Delay", a.delay, 0.01f, 0, 30);
        int e = (int)a.ease;
        if (Combo("Ease", e, kEases, 4)) { a.ease = (UIEase)e; ch = true; }
        ch |= ImGui::Checkbox("Loop", &a.loop); ImGui::SameLine(); ch |= ImGui::Checkbox("Ping-pong", &a.pingPong);
        int tr = IndexOf(kTriggers, 4, a.trigger);
        if (Combo("Trigger", tr, kTriggers, 4)) { a.trigger = kTriggers[tr]; ch = true; }
        if (ImGui::SmallButton("Play in preview")) g.rt.Play(a.name);
        ImGui::SameLine();
        if (ImGui::SmallButton("Remove")) { g.doc.animations.erase(g.doc.animations.begin() + i); ch = true; ImGui::PopID(); break; }
        ImGui::Separator();
        ImGui::PopID();
    }
    if (ImGui::Button("+ Animation")) {
        UIAnimation a; a.name = "Anim" + std::to_string(g.doc.animations.size() + 1); a.widget = g.sel;
        g.doc.animations.push_back(a); ch = true;
    }
    if (ch) Rebuild();
}

void DrawPreview() {
    ImGui::SetNextItemWidth(220);
    if (ImGui::BeginCombo("Resolution", kRes[g.resIdx].name)) {
        for (int i = 0; i < 6; ++i) if (ImGui::Selectable(kRes[i].name, i == g.resIdx)) g.resIdx = i;
        ImGui::EndCombo();
    }
    float rw = kRes[g.resIdx].w, rh = kRes[g.resIdx].h;
    if (g.resIdx == 5) {
        ImGui::SameLine(); ImGui::SetNextItemWidth(160); ImGui::DragFloat("W", &g.customW, 1, 120, 4000);
        ImGui::SameLine(); ImGui::SetNextItemWidth(160); ImGui::DragFloat("H", &g.customH, 1, 120, 4000);
        rw = g.customW; rh = g.customH;
    }
    ImGui::SameLine();
    if (ImGui::Checkbox("Live (interactive)", &g.live)) Rebuild();
    ImGui::SameLine();
    if (ImGui::Button("Restart")) g.rt.SetDocument(g.doc);

    ImVec2 avail = ImGui::GetContentRegionAvail();
    avail.y = std::max(avail.y, 120.f);
    float s = std::min(avail.x / rw, avail.y / rh);
    if (s <= 0) return;
    float pw = rw * s, ph = rh * s;
    ImVec2 o = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##uipreview", ImVec2(pw, ph));
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(o, ImVec2(o.x + pw, o.y + ph), IM_COL32(24, 26, 30, 255));
    dl->AddRect(o, ImVec2(o.x + pw, o.y + ph), IM_COL32(90, 95, 105, 255));

    // The runtime lays out at the chosen logical resolution; the input is mapped back from preview pixels.
    UIInput in = UIGatherInput(o.x, o.y, hov && g.live, hov && g.live);
    in.mx /= s; in.my /= s;
    float dt = g.live ? ImGui::GetIO().DeltaTime : 0.f;
    g.rt.Update(dt, rw, rh, in);
    // Draw at logical size scaled down by pushing a transform via the offset/size contract.
    if (s == 1.f) UIDrawToImGui(dl, g.rt.Draws(), o.x, o.y, pw, ph);
    else {
        std::vector<UIDraw> scaled = g.rt.Draws();
        for (auto& d : scaled) { d.r.x *= s; d.r.y *= s; d.r.w *= s; d.r.h *= s; d.fontSize *= s; d.rounding *= s; d.borderSize *= s; }
        UIDrawToImGui(dl, scaled, o.x, o.y, pw, ph);
    }
    UIRect r;
    if (!g.sel.empty() && g.rt.RectOf(g.sel, r))
        dl->AddRect(ImVec2(o.x + r.x * s, o.y + r.y * s), ImVec2(o.x + (r.x + r.w) * s, o.y + (r.y + r.h) * s),
                    IM_COL32(255, 200, 40, 255), 0, 0, 2.f);
    // Click-to-select in edit mode: topmost widget under the pointer.
    if (!g.live && hov && ImGui::IsMouseClicked(0)) {
        ImVec2 m = ImGui::GetMousePos();
        float mx = (m.x - o.x) / s, my = (m.y - o.y) / s;
        std::string pick;
        struct Walk { static void Go(const UIWidget& w, const UIRuntime& rt, float mx, float my, std::string& pick) {
            UIRect rr;
            if (rt.RectOf(w.id, rr) && rr.Contains(mx, my)) pick = w.id;
            for (auto& c : w.children) Go(c, rt, mx, my, pick);
        } };
        Walk::Go(g.doc.root, g.rt, mx, my, pick);
        if (!pick.empty()) g.sel = pick;
    }
}

} // namespace

void EditorApp::DrawUIDesigner() {
    if (!showUIDesigner) return;
    if (!g.init) { g.init = true; g.sel.clear(); Rebuild(); g.dirty = false; }
    ImGui::SetNextWindowSize(ImVec2(1180, 700), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("UI Designer", &showUIDesigner)) { ImGui::End(); return; }

    // Toolbar
    if (ImGui::Button("New")) { g.doc = UIDocument(); g.sel.clear(); g.status = "New document"; Rebuild(); g.dirty = false; }
    ImGui::SameLine(); ImGui::SetNextItemWidth(320); ImGui::InputText("##path", &g.path);
    ImGui::SameLine();
    if (ImGui::Button("Load")) {
        UIDocument d; std::string err;
        if (UILoad(g.path, d, &err)) { g.doc = d; g.sel.clear(); Rebuild(); g.dirty = false; g.status = "Loaded " + g.path; }
        else g.status = "Load failed: " + err;
    }
    ImGui::SameLine();
    if (ImGui::Button("Save")) { g.status = UISave(g.doc, g.path) ? "Saved " + g.path : "Save failed: " + g.path; if (g.status[0] == 'S' && g.status[1] == 'a' && g.status[2] == 'v' && g.status[3] == 'e' && g.status[4] == 'd') g.dirty = false; }
    ImGui::SameLine();
    ImGui::TextDisabled("%s%s", g.dirty ? "* " : "", g.status.c_str());
    ImGui::TextDisabled("In Lua: UI.load(\"%s\") then Events.on(target, fn).", g.path.c_str());
    ImGui::Separator();

    float h = ImGui::GetContentRegionAvail().y;
    ImGui::BeginChild("##left", ImVec2(250, h), true);
    ImGui::TextUnformatted("Add Widget");
    for (UIKind k : kKinds) {
        if (ImGui::Button(UIKindName(k), ImVec2(112, 0))) AddWidget(k);
        if ((&k - kKinds) % 2 == 0) ImGui::SameLine();
    }
    ImGui::NewLine(); ImGui::Separator();
    ImGui::TextUnformatted("Hierarchy");
    if (ImGui::SmallButton("Up")) MoveSel(-1);
    ImGui::SameLine(); if (ImGui::SmallButton("Down")) MoveSel(1);
    ImGui::SameLine(); if (ImGui::SmallButton("Duplicate")) DuplicateSel();
    ImGui::SameLine(); if (ImGui::SmallButton("Delete")) DeleteSel();
    ImGui::BeginChild("##tree", ImVec2(0, 0), false);
    DrawTree(g.doc.root);
    ImGui::EndChild();
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##center", ImVec2(ImGui::GetContentRegionAvail().x - 380, h), true);
    DrawPreview();
    if (!g.problems.empty()) {
        ImGui::Separator();
        for (auto& p : g.problems) ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "! %s", p.c_str());
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##right", ImVec2(0, h), true);
    if (ImGui::BeginTabBar("##uitabs")) {
        if (ImGui::BeginTabItem("Inspector")) { DrawInspector(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Themes")) { DrawThemes(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Fonts")) { DrawFonts(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Animations")) { DrawAnimations(); ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }
    ImGui::EndChild();
    ImGui::End();
}

} // namespace strata
