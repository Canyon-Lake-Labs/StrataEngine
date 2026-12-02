// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "UI/UITools.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>

namespace strata {

namespace {
struct KindName { UIKind k; const char* n; };
const KindName kKinds[] = {
    {UIKind::Canvas, "Canvas"}, {UIKind::Panel, "Panel"}, {UIKind::Container, "Container"},
    {UIKind::Button, "Button"}, {UIKind::Text, "Text"}, {UIKind::Image, "Image"},
    {UIKind::ScrollView, "ScrollView"}, {UIKind::InputField, "InputField"}, {UIKind::Slider, "Slider"},
    {UIKind::Checkbox, "Checkbox"}, {UIKind::Dropdown, "Dropdown"}, {UIKind::ProgressBar, "ProgressBar"},
    {UIKind::List, "List"}};
float Clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
} // namespace

const char* UIKindName(UIKind k) { for (auto& e : kKinds) if (e.k == k) return e.n; return "Panel"; }
bool UIKindFromName(const std::string& s, UIKind& out) {
    for (auto& e : kKinds) if (s == e.n) { out = e.k; return true; }
    return false;
}
const char* UILayoutName(UILayout l) {
    switch (l) { case UILayout::Horizontal: return "Horizontal"; case UILayout::Vertical: return "Vertical";
                 case UILayout::Grid: return "Grid"; default: return "None"; }
}
static UILayout LayoutFromName(const std::string& s) {
    if (s == "Horizontal") return UILayout::Horizontal;
    if (s == "Vertical") return UILayout::Vertical;
    if (s == "Grid") return UILayout::Grid;
    return UILayout::None;
}
const char* UIEaseName(UIEase e) {
    switch (e) { case UIEase::EaseIn: return "EaseIn"; case UIEase::EaseOut: return "EaseOut";
                 case UIEase::EaseInOut: return "EaseInOut"; default: return "Linear"; }
}
static UIEase EaseFromName(const std::string& s) {
    if (s == "EaseIn") return UIEase::EaseIn;
    if (s == "EaseOut") return UIEase::EaseOut;
    if (s == "EaseInOut") return UIEase::EaseInOut;
    return UIEase::Linear;
}
float UIApplyEase(UIEase e, float t) {
    t = Clamp01(t);
    switch (e) {
        case UIEase::EaseIn: return t * t;
        case UIEase::EaseOut: return 1 - (1 - t) * (1 - t);
        case UIEase::EaseInOut: return t < 0.5f ? 2 * t * t : 1 - 2 * (1 - t) * (1 - t);
        default: return t;
    }
}

// ---------------------------------------------------------------- themes
UITheme UIDefaultTheme(const std::string& name) {
    UITheme t; t.name = name;
    const bool light = name == "Light";
    auto C = [](float r, float g, float b, float a = 1) { return UIColor{r, g, b, a}; };
    t.colors["panel"]      = light ? C(.92f, .93f, .95f, .96f) : C(.13f, .14f, .17f, .92f);
    t.colors["border"]     = light ? C(.70f, .72f, .76f) : C(.30f, .32f, .38f);
    t.colors["text"]       = light ? C(.10f, .11f, .13f) : C(.92f, .93f, .96f);
    t.colors["textMuted"]  = light ? C(.40f, .42f, .46f) : C(.62f, .65f, .70f);
    t.colors["button"]     = light ? C(.82f, .85f, .90f) : C(.22f, .25f, .32f);
    t.colors["buttonHover"]= light ? C(.74f, .80f, .90f) : C(.30f, .35f, .46f);
    t.colors["buttonDown"] = light ? C(.62f, .72f, .88f) : C(.18f, .30f, .52f);
    t.colors["primary"]    = C(.20f, .50f, .90f);
    t.colors["danger"]     = C(.85f, .25f, .25f);
    t.colors["field"]      = light ? C(1, 1, 1) : C(.08f, .09f, .11f);
    t.colors["accent"]     = C(.25f, .65f, .95f);
    t.colors["track"]      = light ? C(.78f, .80f, .84f) : C(.20f, .22f, .27f);
    return t;
}
UIColor UIThemeColor(const UITheme& t, const std::string& key) {
    auto it = t.colors.find(key);
    if (it != t.colors.end()) return it->second;
    const UITheme def = UIDefaultTheme("Dark");
    auto d = def.colors.find(key);
    return d != def.colors.end() ? d->second : UIColor{};
}

UIDocument::UIDocument() {
    root.kind = UIKind::Canvas; root.id = "Canvas";
    root.anchorMinX = root.anchorMinY = 0; root.anchorMaxX = root.anchorMaxY = 1;
    root.posX = root.posY = 0; root.sizeX = root.sizeY = 0; root.pivotX = root.pivotY = 0;
    themes.push_back(UIDefaultTheme("Dark"));
    themes.push_back(UIDefaultTheme("Light"));
    fonts.push_back(UIFont{});
}

// ---------------------------------------------------------------- JSON
namespace {
Json ColJ(const UIColor& c) { return Json::array({c.r, c.g, c.b, c.a}); }
UIColor ColFrom(const Json& j, UIColor def = {}) {
    if (!j.is_array() || j.size() < 3) return def;
    UIColor c; c.r = j[0].get<float>(); c.g = j[1].get<float>(); c.b = j[2].get<float>();
    c.a = j.size() > 3 ? j[3].get<float>() : 1.f;
    return c;
}

Json WidgetJ(const UIWidget& w) {
    Json j;
    j["type"] = UIKindName(w.kind); j["id"] = w.id;
    if (!w.visible) j["visible"] = false;
    if (!w.interactable) j["interactable"] = false;
    j["anchorMin"] = Json::array({w.anchorMinX, w.anchorMinY});
    j["anchorMax"] = Json::array({w.anchorMaxX, w.anchorMaxY});
    j["pos"] = Json::array({w.posX, w.posY});
    j["size"] = Json::array({w.sizeX, w.sizeY});
    j["pivot"] = Json::array({w.pivotX, w.pivotY});
    if (w.layout != UILayout::None) {
        j["layout"] = UILayoutName(w.layout); j["spacing"] = w.spacing; j["padding"] = w.padding;
        j["columns"] = w.columns; j["cell"] = Json::array({w.cellW, w.cellH}); j["childAlign"] = w.childAlign;
    }
    if (w.prefW != 0 || w.prefH != 0) j["pref"] = Json::array({w.prefW, w.prefH});
    if (w.flex != 1) j["flex"] = w.flex;
    if (!w.text.empty()) j["text"] = w.text;
    if (!w.placeholder.empty()) j["placeholder"] = w.placeholder;
    if (!w.image.empty()) j["image"] = w.image;
    if (!w.font.empty()) j["font"] = w.font;
    j["fontSize"] = w.fontSize; j["textAlign"] = w.textAlign;
    if (!w.style.empty()) j["style"] = w.style;
    if (w.hasColor) j["color"] = ColJ(w.color);
    if (w.hasTextColor) j["textColor"] = ColJ(w.textColor);
    if (w.kind == UIKind::Slider || w.kind == UIKind::ProgressBar) {
        j["value"] = w.value; j["min"] = w.minValue; j["max"] = w.maxValue;
    }
    if (w.checked) j["checked"] = true;
    if (!w.items.empty()) j["items"] = w.items;
    if (w.selected != 0) j["selected"] = w.selected;
    j["rowHeight"] = w.rowHeight;
    if (w.contentHeight != 0) j["contentHeight"] = w.contentHeight;
    if (!w.events.empty()) {
        Json ev = Json::array();
        for (auto& e : w.events) ev.push_back({{"event", e.event}, {"action", e.action}, {"target", e.target}});
        j["events"] = ev;
    }
    if (!w.breakpoints.empty()) {
        Json bp = Json::array();
        for (auto& b : w.breakpoints) {
            Json o; o["maxWidth"] = b.maxWidth;
            if (b.setVisible) o["visible"] = b.visible;
            if (b.setLayout) o["layout"] = UILayoutName(b.layout);
            if (b.setColumns) o["columns"] = b.columns;
            if (b.setFontSize) o["fontSize"] = b.fontSize;
            bp.push_back(o);
        }
        j["breakpoints"] = bp;
    }
    if (!w.children.empty()) {
        Json ch = Json::array();
        for (auto& c : w.children) ch.push_back(WidgetJ(c));
        j["children"] = ch;
    }
    return j;
}

UIWidget WidgetFrom(const Json& j, int depth = 0) {
    UIWidget w;
    if (!j.is_object() || depth > 64) return w;
    UIKindFromName(GetOr<std::string>(j, "type", "Panel"), w.kind);
    w.id = GetOr<std::string>(j, "id", "Widget");
    w.visible = GetOr<bool>(j, "visible", true);
    w.interactable = GetOr<bool>(j, "interactable", true);
    auto pair = [&](const char* k, float& a, float& b) {
        if (j.contains(k) && j[k].is_array() && j[k].size() >= 2) { a = j[k][0].get<float>(); b = j[k][1].get<float>(); }
    };
    pair("anchorMin", w.anchorMinX, w.anchorMinY); pair("anchorMax", w.anchorMaxX, w.anchorMaxY);
    pair("pos", w.posX, w.posY); pair("size", w.sizeX, w.sizeY); pair("pivot", w.pivotX, w.pivotY);
    w.layout = LayoutFromName(GetOr<std::string>(j, "layout", "None"));
    w.spacing = GetOr<float>(j, "spacing", 6); w.padding = GetOr<float>(j, "padding", 8);
    w.columns = std::max(1, GetOr<int>(j, "columns", 2));
    pair("cell", w.cellW, w.cellH); w.childAlign = GetOr<int>(j, "childAlign", 1);
    pair("pref", w.prefW, w.prefH); w.flex = GetOr<float>(j, "flex", 1);
    w.text = GetOr<std::string>(j, "text", ""); w.placeholder = GetOr<std::string>(j, "placeholder", "");
    w.image = GetOr<std::string>(j, "image", ""); w.font = GetOr<std::string>(j, "font", "");
    w.fontSize = GetOr<float>(j, "fontSize", 18); w.textAlign = GetOr<int>(j, "textAlign", 1);
    w.style = GetOr<std::string>(j, "style", "");
    if (j.contains("color")) { w.hasColor = true; w.color = ColFrom(j["color"]); }
    if (j.contains("textColor")) { w.hasTextColor = true; w.textColor = ColFrom(j["textColor"]); }
    w.value = GetOr<float>(j, "value", 0); w.minValue = GetOr<float>(j, "min", 0); w.maxValue = GetOr<float>(j, "max", 1);
    w.checked = GetOr<bool>(j, "checked", false);
    if (j.contains("items") && j["items"].is_array())
        for (auto& it : j["items"]) if (it.is_string()) w.items.push_back(it.get<std::string>());
    w.selected = GetOr<int>(j, "selected", 0);
    w.rowHeight = GetOr<float>(j, "rowHeight", 28); w.contentHeight = GetOr<float>(j, "contentHeight", 0);
    if (j.contains("events") && j["events"].is_array())
        for (auto& e : j["events"]) {
            UIEventBinding b;
            b.event = GetOr<std::string>(e, "event", "click"); b.action = GetOr<std::string>(e, "action", "emit");
            b.target = GetOr<std::string>(e, "target", "");
            w.events.push_back(b);
        }
    if (j.contains("breakpoints") && j["breakpoints"].is_array())
        for (auto& e : j["breakpoints"]) {
            UIBreakpoint b; b.maxWidth = GetOr<float>(e, "maxWidth", 600);
            if (e.contains("visible")) { b.setVisible = true; b.visible = e["visible"].get<bool>(); }
            if (e.contains("layout")) { b.setLayout = true; b.layout = LayoutFromName(e["layout"].get<std::string>()); }
            if (e.contains("columns")) { b.setColumns = true; b.columns = std::max(1, e["columns"].get<int>()); }
            if (e.contains("fontSize")) { b.setFontSize = true; b.fontSize = e["fontSize"].get<float>(); }
            w.breakpoints.push_back(b);
        }
    if (j.contains("children") && j["children"].is_array())
        for (auto& c : j["children"]) w.children.push_back(WidgetFrom(c, depth + 1));
    return w;
}
} // namespace

Json UIToJson(const UIDocument& d) {
    Json j;
    j["format"] = "strui"; j["version"] = 1; j["name"] = d.name;
    j["reference"] = Json::array({d.refW, d.refH});
    j["scaleWithScreen"] = d.scaleWithScreen; j["match"] = d.match;
    j["theme"] = d.theme;
    Json th = Json::array();
    for (auto& t : d.themes) {
        Json o; o["name"] = t.name; o["rounding"] = t.rounding; o["borderSize"] = t.borderSize;
        Json c = Json::object();
        for (auto& kv : t.colors) c[kv.first] = ColJ(kv.second);
        o["colors"] = c; th.push_back(o);
    }
    j["themes"] = th;
    Json fo = Json::array();
    for (auto& f : d.fonts) fo.push_back({{"name", f.name}, {"path", f.path}, {"size", f.size}, {"bold", f.bold}});
    j["fonts"] = fo;
    Json an = Json::array();
    for (auto& a : d.animations)
        an.push_back({{"name", a.name}, {"widget", a.widget}, {"prop", a.prop}, {"from", a.from}, {"to", a.to},
                      {"duration", a.duration}, {"delay", a.delay}, {"ease", UIEaseName(a.ease)},
                      {"loop", a.loop}, {"pingPong", a.pingPong}, {"trigger", a.trigger}});
    j["animations"] = an;
    j["root"] = WidgetJ(d.root);
    return j;
}

UIDocument UIFromJson(const Json& j) {
    UIDocument d;
    if (!j.is_object()) return d;
    d.name = GetOr<std::string>(j, "name", "UI");
    if (j.contains("reference") && j["reference"].is_array() && j["reference"].size() >= 2) {
        d.refW = std::max(1.f, j["reference"][0].get<float>()); d.refH = std::max(1.f, j["reference"][1].get<float>());
    }
    d.scaleWithScreen = GetOr<bool>(j, "scaleWithScreen", true);
    d.match = Clamp01(GetOr<float>(j, "match", 0.5f));
    if (j.contains("themes") && j["themes"].is_array() && !j["themes"].empty()) {
        d.themes.clear();
        for (auto& o : j["themes"]) {
            UITheme t = UIDefaultTheme(GetOr<std::string>(o, "name", "Dark") == "Light" ? "Light" : "Dark");
            t.name = GetOr<std::string>(o, "name", "Theme");
            t.rounding = GetOr<float>(o, "rounding", 4); t.borderSize = GetOr<float>(o, "borderSize", 1);
            if (o.contains("colors") && o["colors"].is_object())
                for (auto it = o["colors"].begin(); it != o["colors"].end(); ++it) t.colors[it.key()] = ColFrom(it.value());
            d.themes.push_back(t);
        }
    }
    d.theme = std::max(0, std::min(GetOr<int>(j, "theme", 0), (int)d.themes.size() - 1));
    if (j.contains("fonts") && j["fonts"].is_array() && !j["fonts"].empty()) {
        d.fonts.clear();
        for (auto& o : j["fonts"]) {
            UIFont f; f.name = GetOr<std::string>(o, "name", "Default"); f.path = GetOr<std::string>(o, "path", "");
            f.size = GetOr<float>(o, "size", 18); f.bold = GetOr<bool>(o, "bold", false);
            d.fonts.push_back(f);
        }
    }
    if (j.contains("animations") && j["animations"].is_array())
        for (auto& o : j["animations"]) {
            UIAnimation a; a.name = GetOr<std::string>(o, "name", "Anim"); a.widget = GetOr<std::string>(o, "widget", "");
            a.prop = GetOr<std::string>(o, "prop", "alpha"); a.from = GetOr<float>(o, "from", 0); a.to = GetOr<float>(o, "to", 1);
            a.duration = std::max(0.001f, GetOr<float>(o, "duration", 0.3f)); a.delay = GetOr<float>(o, "delay", 0);
            a.ease = EaseFromName(GetOr<std::string>(o, "ease", "EaseOut"));
            a.loop = GetOr<bool>(o, "loop", false); a.pingPong = GetOr<bool>(o, "pingPong", false);
            a.trigger = GetOr<std::string>(o, "trigger", "");
            d.animations.push_back(a);
        }
    if (j.contains("root")) { d.root = WidgetFrom(j["root"]); d.root.kind = UIKind::Canvas; }
    return d;
}

bool UISave(const UIDocument& d, const std::string& path) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f << UIToJson(d).dump(2);
    return (bool)f;
}

bool UILoad(const std::string& path, UIDocument& out, std::string* err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { if (err) *err = "cannot open " + path; return false; }
    Json j = Json::parse(f, nullptr, false);
    if (j.is_discarded() || !j.is_object()) { if (err) *err = "not valid JSON: " + path; return false; }
    out = UIFromJson(j);
    return true;
}

// ---------------------------------------------------------------- widget helpers
UIWidget UINewWidget(UIKind kind, const std::string& id) {
    UIWidget w; w.kind = kind; w.id = id;
    switch (kind) {
        case UIKind::Canvas: w.anchorMinX = w.anchorMinY = 0; w.anchorMaxX = w.anchorMaxY = 1; w.sizeX = w.sizeY = 0; break;
        case UIKind::Panel: w.sizeX = 240; w.sizeY = 160; break;
        case UIKind::Container: w.sizeX = 240; w.sizeY = 160; w.layout = UILayout::Vertical; break;
        case UIKind::Button: w.sizeX = 160; w.sizeY = 40; w.text = "Button"; break;
        case UIKind::Text: w.sizeX = 160; w.sizeY = 28; w.text = "Text"; w.textAlign = 0; break;
        case UIKind::Image: w.sizeX = 96; w.sizeY = 96; break;
        case UIKind::ScrollView: w.sizeX = 260; w.sizeY = 180; w.layout = UILayout::Vertical; break;
        case UIKind::InputField: w.sizeX = 220; w.sizeY = 34; w.placeholder = "Type here..."; w.textAlign = 0; break;
        case UIKind::Slider: w.sizeX = 220; w.sizeY = 24; w.value = 0.5f; break;
        case UIKind::Checkbox: w.sizeX = 180; w.sizeY = 26; w.text = "Checkbox"; break;
        case UIKind::Dropdown: w.sizeX = 200; w.sizeY = 34; w.items = {"Option A", "Option B", "Option C"}; w.textAlign = 0; break;
        case UIKind::ProgressBar: w.sizeX = 220; w.sizeY = 18; w.value = 0.5f; break;
        case UIKind::List: w.sizeX = 220; w.sizeY = 160; w.items = {"Item 1", "Item 2", "Item 3"}; w.textAlign = 0; break;
    }
    return w;
}

UIWidget* UIFind(UIWidget& w, const std::string& id) {
    if (w.id == id) return &w;
    for (auto& c : w.children) if (UIWidget* r = UIFind(c, id)) return r;
    return nullptr;
}
const UIWidget* UIFind(const UIWidget& w, const std::string& id) {
    if (w.id == id) return &w;
    for (auto& c : w.children) if (const UIWidget* r = UIFind(c, id)) return r;
    return nullptr;
}
UIWidget* UIFindParent(UIWidget& w, const UIWidget* child) {
    for (auto& c : w.children) {
        if (&c == child) return &w;
        if (UIWidget* r = UIFindParent(c, child)) return r;
    }
    return nullptr;
}
std::string UIUniqueId(const UIDocument& d, const std::string& base) {
    if (!UIFind(d.root, base)) return base;
    for (int i = 2;; ++i) {
        std::string n = base + std::to_string(i);
        if (!UIFind(d.root, n)) return n;
    }
}

namespace {
void CollectIds(const UIWidget& w, std::map<std::string, int>& ids) { ++ids[w.id]; for (auto& c : w.children) CollectIds(c, ids); }
void ValidateWidget(const UIDocument& d, const UIWidget& w, std::vector<std::string>& out) {
    static const std::set<std::string> evs = {"click", "change", "submit", "hover"};
    static const std::set<std::string> acts = {"emit", "show", "hide", "toggle", "play"};
    for (auto& b : w.events) {
        if (!evs.count(b.event)) out.push_back(w.id + ": unknown event '" + b.event + "'");
        if (!acts.count(b.action)) { out.push_back(w.id + ": unknown action '" + b.action + "'"); continue; }
        if (b.target.empty()) out.push_back(w.id + ": " + b.event + " -> " + b.action + " has no target");
        else if (b.action == "play") {
            bool found = false;
            for (auto& a : d.animations) if (a.name == b.target) found = true;
            if (!found) out.push_back(w.id + ": plays unknown animation '" + b.target + "'");
        } else if (b.action != "emit" && !UIFind(d.root, b.target)) out.push_back(w.id + ": " + b.action + " targets unknown widget '" + b.target + "'");
    }
    for (auto& c : w.children) ValidateWidget(d, c, out);
}
} // namespace

std::vector<std::string> UIValidate(const UIDocument& d) {
    std::vector<std::string> out;
    std::map<std::string, int> ids; CollectIds(d.root, ids);
    for (auto& kv : ids) if (kv.second > 1) out.push_back("duplicate widget id '" + kv.first + "'");
    for (auto& a : d.animations) {
        if (!UIFind(d.root, a.widget)) out.push_back("animation '" + a.name + "' targets unknown widget '" + a.widget + "'");
        if (a.prop != "alpha" && a.prop != "x" && a.prop != "y" && a.prop != "scale")
            out.push_back("animation '" + a.name + "' has unknown property '" + a.prop + "'");
    }
    ValidateWidget(d, d.root, out);
    return out;
}

// ---------------------------------------------------------------- runtime: state accessors
namespace {
UIRect Intersect(const UIRect& a, const UIRect& b) {
    float x0 = std::max(a.x, b.x), y0 = std::max(a.y, b.y);
    float x1 = std::min(a.x + a.w, b.x + b.w), y1 = std::min(a.y + a.h, b.y + b.h);
    return {x0, y0, std::max(0.f, x1 - x0), std::max(0.f, y1 - y0)};
}
bool WantsPointer(UIKind k) {
    return k != UIKind::Canvas && k != UIKind::Container && k != UIKind::Text && k != UIKind::Image;
}
float Lerp(float a, float b, float t) { return a + (b - a) * t; }
UIColor WithAlpha(UIColor c, float a) { c.a *= a; return c; }
} // namespace

void UIRuntime::SetDocument(const UIDocument& d) {
    m_doc = d; m_state.clear(); m_active.clear(); m_nodes.clear(); m_draws.clear();
    m_focus.clear(); m_capture.clear(); m_hover.clear(); m_overUI = false;
    for (int i = 0; i < (int)m_doc.animations.size(); ++i)
        if (m_doc.animations[i].trigger == "show") StartAnim(i, false);
}

bool UIRuntime::SetText(const std::string& id, const std::string& t) {
    if (!UIFind(m_doc.root, id)) return false;
    auto& s = St(id); s.hasText = true; s.text = t; return true;
}
bool UIRuntime::SetValue(const std::string& id, float v) {
    const UIWidget* w = UIFind(m_doc.root, id); if (!w) return false;
    auto& s = St(id); s.hasValue = true;
    s.value = std::max(std::min(v, std::max(w->minValue, w->maxValue)), std::min(w->minValue, w->maxValue));
    return true;
}
bool UIRuntime::SetChecked(const std::string& id, bool c) {
    if (!UIFind(m_doc.root, id)) return false;
    auto& s = St(id); s.hasChecked = true; s.checked = c; return true;
}
bool UIRuntime::SetVisible(const std::string& id, bool v) {
    if (!UIFind(m_doc.root, id)) return false;
    auto& s = St(id); s.hasVisible = true; s.visible = v; return true;
}
bool UIRuntime::SetItems(const std::string& id, const std::vector<std::string>& items) {
    if (!UIFind(m_doc.root, id)) return false;
    auto& s = St(id); s.hasItems = true; s.items = items; s.hasSelected = true; s.selected = 0; return true;
}
bool UIRuntime::SetSelected(const std::string& id, int idx) {
    const UIWidget* w = UIFind(m_doc.root, id); if (!w) return false;
    auto it = m_state.find(id);
    int n = (it != m_state.end() && it->second.hasItems) ? (int)it->second.items.size() : (int)w->items.size();
    auto& s = St(id); s.hasSelected = true; s.selected = n > 0 ? std::max(0, std::min(idx, n - 1)) : 0; return true;
}
bool UIRuntime::GetText(const std::string& id, std::string& out) const {
    const UIWidget* w = UIFind(m_doc.root, id); if (!w) return false;
    auto it = m_state.find(id);
    out = (it != m_state.end() && it->second.hasText) ? it->second.text : w->text;
    return true;
}
bool UIRuntime::GetValue(const std::string& id, float& out) const {
    const UIWidget* w = UIFind(m_doc.root, id); if (!w) return false;
    auto it = m_state.find(id);
    out = (it != m_state.end() && it->second.hasValue) ? it->second.value : w->value;
    return true;
}
bool UIRuntime::GetChecked(const std::string& id, bool& out) const {
    const UIWidget* w = UIFind(m_doc.root, id); if (!w) return false;
    auto it = m_state.find(id);
    out = (it != m_state.end() && it->second.hasChecked) ? it->second.checked : w->checked;
    return true;
}
bool UIRuntime::IsVisible(const std::string& id) const {
    const UIWidget* w = UIFind(m_doc.root, id); if (!w) return false;
    auto it = m_state.find(id);
    return (it != m_state.end() && it->second.hasVisible) ? it->second.visible : w->visible;
}
bool UIRuntime::EffVisible(const UIWidget& w) const {
    auto it = m_state.find(w.id);
    return (it != m_state.end() && it->second.hasVisible) ? it->second.visible : w.visible;
}
bool UIRuntime::RectOf(const std::string& id, UIRect& out) const {
    for (auto& n : m_nodes) if (n.w->id == id) { out = n.rect; return true; }
    return false;
}

// ---------------------------------------------------------------- animations
void UIRuntime::StartAnim(int idx, bool rev) {
    if (idx < 0 || idx >= (int)m_doc.animations.size()) return;
    const UIAnimation& a = m_doc.animations[idx];
    for (size_t i = 0; i < m_active.size(); ++i) {
        const UIAnimation& o = m_doc.animations[m_active[i].anim];
        if (o.widget == a.widget && o.prop == a.prop) { m_active.erase(m_active.begin() + i); break; }
    }
    m_active.push_back({idx, 0, rev});
    auto& s = St(a.widget);
    float v = rev ? a.to : a.from;
    if (a.prop == "alpha") s.animAlpha = v; else if (a.prop == "x") s.animX = v;
    else if (a.prop == "y") s.animY = v; else if (a.prop == "scale") s.animScale = v;
}

bool UIRuntime::Play(const std::string& name) {
    for (int i = 0; i < (int)m_doc.animations.size(); ++i)
        if (m_doc.animations[i].name == name) { StartAnim(i, false); return true; }
    return false;
}

static void ApplyAnim(UIWidgetState& s, const std::string& prop, float v) {
    if (prop == "alpha") s.animAlpha = v; else if (prop == "x") s.animX = v;
    else if (prop == "y") s.animY = v; else if (prop == "scale") s.animScale = v;
}

// ---------------------------------------------------------------- layout
namespace {
struct Eff { UILayout layout; int columns; float fontSize; bool visible; };
Eff Effective(const UIWidget& w, float logicalW, bool visible) {
    Eff e{w.layout, w.columns, w.fontSize, visible};
    std::vector<const UIBreakpoint*> hit;
    for (auto& b : w.breakpoints) if (logicalW <= b.maxWidth) hit.push_back(&b);
    std::sort(hit.begin(), hit.end(), [](auto* a, auto* b) { return a->maxWidth > b->maxWidth; });   // smallest wins last
    for (auto* b : hit) {
        if (b->setVisible) e.visible = b->visible;
        if (b->setLayout) e.layout = b->layout;
        if (b->setColumns) e.columns = b->columns;
        if (b->setFontSize) e.fontSize = b->fontSize;
    }
    return e;
}
} // namespace

void UIRuntime::Layout(const UIWidget& w, UIRect rect, const UIRect* clip, float alpha) {
    auto& st = St(w.id);
    Eff eff = Effective(w, m_cw, EffVisible(w));
    if (!eff.visible) return;
    const float s = m_scale;
    // animation transform: translate then scale about the centre
    rect.x += st.animX * s; rect.y += st.animY * s;
    if (st.animScale != 1.f) {
        float cx = rect.x + rect.w * 0.5f, cy = rect.y + rect.h * 0.5f;
        rect.w *= st.animScale; rect.h *= st.animScale; rect.x = cx - rect.w * 0.5f; rect.y = cy - rect.h * 0.5f;
    }
    alpha *= st.animAlpha;

    Node n{&w, rect, clip ? *clip : UIRect{}, clip != nullptr, alpha, eff.fontSize * s, 0};
    const size_t idx = m_nodes.size();
    m_nodes.push_back(n);

    const bool scrolls = w.kind == UIKind::ScrollView;
    UIRect inner = rect;
    UIRect childClip = clip ? *clip : rect;
    bool useClip = clip != nullptr;
    if (scrolls) { childClip = clip ? Intersect(*clip, rect) : rect; useClip = true; }

    std::vector<const UIWidget*> kids;
    for (auto& c : w.children) {
        Eff ce = Effective(c, m_cw, EffVisible(c));
        if (ce.visible) kids.push_back(&c);
    }

    // content size for scroll views
    float contentH = rect.h;
    if (scrolls) {
        if (w.contentHeight > 0) contentH = w.contentHeight * s;
        else if (eff.layout == UILayout::Vertical) {
            float sum = 2 * w.padding * s;
            for (size_t i = 0; i < kids.size(); ++i) sum += (kids[i]->prefH > 0 ? kids[i]->prefH : w.rowHeight) * s + (i ? w.spacing * s : 0);
            contentH = std::max(rect.h, sum);
        }
        st.maxScroll = std::max(0.f, contentH - rect.h);
        st.scroll = std::max(0.f, std::min(st.scroll, st.maxScroll));
        inner = {rect.x, rect.y - st.scroll, rect.w, contentH};
        m_nodes[idx].contentH = contentH;
    }

    auto place = [&](const UIWidget& c, UIRect r) { Layout(c, r, useClip ? &childClip : nullptr, alpha); };

    if (eff.layout == UILayout::None) {
        for (auto* c : kids) {
            float aw = (c->anchorMaxX - c->anchorMinX) * inner.w, ah = (c->anchorMaxY - c->anchorMinY) * inner.h;
            float cw = aw + c->sizeX * s, ch = ah + c->sizeY * s;
            float refX = inner.x + c->anchorMinX * inner.w + c->pivotX * aw + c->posX * s;
            float refY = inner.y + c->anchorMinY * inner.h + c->pivotY * ah + c->posY * s;
            place(*c, {refX - c->pivotX * cw, refY - c->pivotY * ch, cw, ch});
        }
        return;
    }
    const float pad = w.padding * s, gap = w.spacing * s;
    UIRect box{inner.x + pad, inner.y + pad, std::max(0.f, inner.w - 2 * pad), std::max(0.f, inner.h - 2 * pad)};
    if (kids.empty()) return;
    if (eff.layout == UILayout::Grid) {
        int cols = std::max(1, eff.columns);
        float cw = w.cellW > 0 ? w.cellW * s : std::max(0.f, (box.w - gap * (cols - 1)) / cols);
        float chh = w.cellH > 0 ? w.cellH * s : 40 * s;
        for (size_t i = 0; i < kids.size(); ++i) {
            int col = (int)i % cols, row = (int)i / cols;
            place(*kids[i], {box.x + col * (cw + gap), box.y + row * (chh + gap), cw, chh});
        }
        if (scrolls && w.contentHeight <= 0) {
            int rows = ((int)kids.size() + cols - 1) / cols;
            float need = 2 * pad + rows * chh + (rows - 1) * gap;
            m_nodes[idx].contentH = need;
            st.maxScroll = std::max(0.f, need - rect.h);
        }
        return;
    }
    const bool horiz = eff.layout == UILayout::Horizontal;
    const float mainLen = horiz ? box.w : box.h, crossLen = horiz ? box.h : box.w;
    float fixed = gap * (kids.size() - 1), flexSum = 0;
    for (auto* c : kids) {
        float pref = horiz ? c->prefW : c->prefH;
        if (pref > 0) fixed += pref * s; else flexSum += std::max(0.f, c->flex);
    }
    float rest = std::max(0.f, mainLen - fixed);
    float pos = horiz ? box.x : box.y;
    for (auto* c : kids) {
        float pref = horiz ? c->prefW : c->prefH, crossPref = horiz ? c->prefH : c->prefW;
        float len = pref > 0 ? pref * s : (flexSum > 0 ? rest * std::max(0.f, c->flex) / flexSum : 0);
        float cross = crossPref > 0 ? std::min(crossPref * s, crossLen) : crossLen;
        float off = w.childAlign == 0 ? 0 : w.childAlign == 2 ? crossLen - cross : (crossLen - cross) * 0.5f;
        if (horiz) place(*c, {pos, box.y + off, len, cross});
        else place(*c, {box.x + off, pos, cross, len});
        pos += len + gap;
    }
}

// ---------------------------------------------------------------- events
void UIRuntime::RunAction(const UIEventBinding& b, const UIWidget& w, float value, const std::string& text) {
    if (b.action == "emit") {
        if (m_sink) m_sink({w.id, b.event, b.action, b.target, value, text});
    } else if (b.action == "show") SetVisible(b.target, true);
    else if (b.action == "hide") SetVisible(b.target, false);
    else if (b.action == "toggle") SetVisible(b.target, !IsVisible(b.target));
    else if (b.action == "play") Play(b.target);
}

void UIRuntime::Emit(const UIWidget& w, const std::string& event, float value, const std::string& text) {
    for (auto& b : w.events) if (b.event == event) RunAction(b, w, value, text);
    if (event == "click" || event == "hover") {
        for (int i = 0; i < (int)m_doc.animations.size(); ++i)
            if (m_doc.animations[i].widget == w.id && m_doc.animations[i].trigger == event) StartAnim(i, false);
    }
}

bool UIRuntime::Fire(const std::string& id, const std::string& event) {
    const UIWidget* w = UIFind(m_doc.root, id); if (!w) return false;
    Emit(*w, event, 0, "");
    return true;
}

// ---------------------------------------------------------------- input
const UIRuntime::Node* UIRuntime::HitTest(float x, float y) const {
    for (size_t i = m_nodes.size(); i-- > 0;) {
        const Node& n = m_nodes[i];
        if (!WantsPointer(n.w->kind) || !n.w->interactable) continue;
        if (!n.rect.Contains(x, y)) continue;
        if (n.hasClip && !n.clip.Contains(x, y)) continue;
        return &n;
    }
    return nullptr;
}

void UIRuntime::Interact(const UIInput& in) {
    const Node* hit = HitTest(in.mx, in.my);
    m_overUI = hit != nullptr;
    // dropdown popups sit above everything
    for (auto& n : m_nodes) {
        if (n.w->kind != UIKind::Dropdown) continue;
        auto& s = St(n.w->id);
        if (!s.dropOpen) continue;
        const auto& items = s.hasItems ? s.items : n.w->items;
        float rh = n.rect.h;
        UIRect pop{n.rect.x, n.rect.y + n.rect.h, n.rect.w, rh * items.size()};
        if (pop.Contains(in.mx, in.my)) { m_overUI = true; }
    }
    std::string hid = hit ? hit->w->id : "";
    if (hid != m_hover) {
        if (!m_hover.empty()) {
            St(m_hover).hover = false;
            for (int i = 0; i < (int)m_doc.animations.size(); ++i)
                if (m_doc.animations[i].widget == m_hover && m_doc.animations[i].trigger == "hover") StartAnim(i, true);
        }
        m_hover = hid;
        if (hit) { St(hid).hover = true; Emit(*hit->w, "hover", 0, ""); }
    }
    if (in.wheel != 0 && hit == nullptr) { /* nothing */ }
    if (in.wheel != 0) {
        for (size_t i = m_nodes.size(); i-- > 0;) {
            const Node& n = m_nodes[i];
            if ((n.w->kind == UIKind::ScrollView || n.w->kind == UIKind::List) && n.rect.Contains(in.mx, in.my)) {
                auto& s = St(n.w->id);
                s.scroll = std::max(0.f, std::min(s.maxScroll, s.scroll - in.wheel * 40 * m_scale));
                break;
            }
        }
    }
    if (in.pressed) {
        // close dropdown popups / pick an item
        bool consumed = false;
        for (auto& n : m_nodes) {
            if (n.w->kind != UIKind::Dropdown) continue;
            auto& s = St(n.w->id);
            if (!s.dropOpen) continue;
            const auto& items = s.hasItems ? s.items : n.w->items;
            UIRect pop{n.rect.x, n.rect.y + n.rect.h, n.rect.w, n.rect.h * items.size()};
            if (pop.Contains(in.mx, in.my) && n.rect.h > 0) {
                int idx = (int)((in.my - pop.y) / n.rect.h);
                idx = std::max(0, std::min(idx, (int)items.size() - 1));
                s.hasSelected = true; s.selected = idx; s.dropOpen = false; consumed = true;
                Emit(*n.w, "change", (float)idx, idx < (int)items.size() ? items[idx] : "");
            } else if (!(hit && hit->w == n.w)) s.dropOpen = false;
        }
        if (!consumed) {
            if (!m_focus.empty() && (!hit || hit->w->id != m_focus)) m_focus.clear();
            if (hit) {
                const UIWidget& w = *hit->w;
                m_capture = w.id; St(w.id).pressed = true;
                if (w.kind == UIKind::InputField) m_focus = w.id;
                if (w.kind == UIKind::Checkbox) {
                    bool c; GetChecked(w.id, c); SetChecked(w.id, !c);
                    Emit(w, "change", c ? 0.f : 1.f, "");
                }
                if (w.kind == UIKind::Dropdown) St(w.id).dropOpen = !St(w.id).dropOpen;
            }
        }
    }
    if (!m_capture.empty()) {
        const Node* cap = nullptr;
        for (auto& n : m_nodes) if (n.w->id == m_capture) { cap = &n; break; }
        if (cap && cap->w->kind == UIKind::Slider && in.down && cap->rect.w > 0) {
            float t = std::max(0.f, std::min(1.f, (in.mx - cap->rect.x) / cap->rect.w));
            float v = cap->w->minValue + (cap->w->maxValue - cap->w->minValue) * t;
            float old = 0; GetValue(cap->w->id, old);
            SetValue(cap->w->id, v);
            GetValue(cap->w->id, v);
            if (v != old) Emit(*cap->w, "change", v, "");
        }
        if (in.released || !in.down) {
            St(m_capture).pressed = false;
            if (cap && cap->w->kind == UIKind::Button && hit && hit->w->id == m_capture) Emit(*cap->w, "click", 0, "");
            m_capture.clear();
        }
    }
    if (!m_focus.empty()) {
        std::string t; GetText(m_focus, t);
        bool changed = false;
        if (!in.typed.empty()) { t += in.typed; changed = true; }
        if (in.backspace && !t.empty()) {
            size_t k = t.size() - 1;
            while (k > 0 && ((unsigned char)t[k] & 0xC0) == 0x80) --k;   // UTF-8 continuation bytes
            t.erase(k); changed = true;
        }
        const UIWidget* w = UIFind(m_doc.root, m_focus);
        if (changed && w) { SetText(m_focus, t); Emit(*w, "change", 0, t); }
        if (in.enter && w) { Emit(*w, "submit", 0, t); m_focus.clear(); }
    }
}

// ---------------------------------------------------------------- frame
void UIRuntime::Update(float dt, float sw, float sh, const UIInput& in) {
    m_time += dt;
    // advance animations
    for (size_t i = 0; i < m_active.size();) {
        Active& a = m_active[i];
        const UIAnimation& an = m_doc.animations[a.anim];
        a.t += dt;
        float local = a.t - (a.rev ? 0.f : an.delay);
        float dur = std::max(0.0001f, an.duration);
        bool done = false;
        float k;
        if (local < 0) k = 0;
        else if (an.loop) {
            float cyc = an.pingPong ? 2 * dur : dur;
            float m = std::fmod(local, cyc);
            k = an.pingPong ? (m < dur ? m / dur : 2 - m / dur) : m / dur;
        } else { k = std::min(1.f, local / dur); done = local >= dur; }
        float e = UIApplyEase(an.ease, k);
        if (a.rev) e = 1 - e;
        ApplyAnim(St(an.widget), an.prop, Lerp(an.from, an.to, e));
        if (done) m_active.erase(m_active.begin() + i); else ++i;
    }
    m_scale = m_doc.scaleWithScreen && m_doc.refW > 0 && m_doc.refH > 0
        ? std::pow(sw / m_doc.refW, 1 - m_doc.match) * std::pow(sh / m_doc.refH, m_doc.match) : 1.f;
    if (m_scale <= 0) m_scale = 1;
    m_cw = sw / m_scale; m_ch = sh / m_scale;
    m_nodes.clear();
    Layout(m_doc.root, {0, 0, sw, sh}, nullptr, 1.f);
    Interact(in);
    BuildDraws();
}

void UIRuntime::BuildDraws() {
    m_draws.clear();
    const UITheme* th = nullptr;
    if (m_doc.theme >= 0 && m_doc.theme < (int)m_doc.themes.size()) th = &m_doc.themes[m_doc.theme];
    UITheme fallback; if (!th) { fallback = UIDefaultTheme("Dark"); th = &fallback; }
    auto col = [&](const std::string& k) { return UIThemeColor(*th, k); };
    const float rnd = th->rounding * m_scale, bs = th->borderSize * m_scale;
    auto rect = [&](const Node& n, UIRect r, UIColor fill, bool border = true) {
        UIDraw d; d.kind = UIDraw::Kind::Rect; d.r = r; d.fill = WithAlpha(fill, n.alpha);
        d.rounding = rnd; if (border && bs > 0) { d.border = WithAlpha(col("border"), n.alpha); d.borderSize = bs; }
        d.source = n.w; m_draws.push_back(d);
    };
    auto text = [&](const Node& n, UIRect r, const std::string& s, UIColor c, int align) {
        UIDraw d; d.kind = UIDraw::Kind::Text; d.r = r; d.text = s; d.fill = WithAlpha(c, n.alpha);
        d.fontSize = n.fontSize; d.font = n.w->font; d.align = align; d.source = n.w; m_draws.push_back(d);
    };
    auto push = [&](const UIRect& r) { UIDraw d; d.kind = UIDraw::Kind::ClipPush; d.r = r; m_draws.push_back(d); };
    auto pop = [&]() { UIDraw d; d.kind = UIDraw::Kind::ClipPop; m_draws.push_back(d); };
    auto tint = [&](const UIWidget& w, const char* key) { return w.hasColor ? w.color : col(key); };
    auto txtc = [&](const UIWidget& w) { return w.hasTextColor ? w.textColor : col("text"); };

    UIRect curClip{}; bool clipped = false;
    for (const Node& n : m_nodes) {
        const UIWidget& w = *n.w;
        const UIWidgetState& s = m_state.count(w.id) ? m_state.at(w.id) : UIWidgetState{};
        // maintain one clip level matching this node's inherited clip
        if (n.hasClip && (!clipped || curClip.x != n.clip.x || curClip.y != n.clip.y || curClip.w != n.clip.w || curClip.h != n.clip.h)) {
            if (clipped) pop();
            push(n.clip); curClip = n.clip; clipped = true;
        } else if (!n.hasClip && clipped) { pop(); clipped = false; }
        const UIRect r = n.rect;
        switch (w.kind) {
        case UIKind::Canvas: case UIKind::Container: break;
        case UIKind::Panel: rect(n, r, tint(w, "panel")); break;
        case UIKind::Button: {
            UIColor c = s.pressed ? col("buttonDown") : s.hover ? col("buttonHover") : col("button");
            if (w.hasColor) { c = w.color; if (s.pressed) { c.r *= .8f; c.g *= .8f; c.b *= .8f; } else if (s.hover) { c.r = std::min(1.f, c.r * 1.15f); c.g = std::min(1.f, c.g * 1.15f); c.b = std::min(1.f, c.b * 1.15f); } }
            else if (w.style == "primary") c = s.pressed ? col("primary") : col("primary");
            else if (w.style == "danger") c = col("danger");
            rect(n, r, c);
            std::string t; GetText(w.id, t); text(n, r, t, txtc(w), 1); break;
        }
        case UIKind::Text: { std::string t; GetText(w.id, t); text(n, r, t, txtc(w), w.textAlign); break; }
        case UIKind::Image: {
            UIDraw d; d.kind = UIDraw::Kind::Image; d.r = r; d.image = w.image;
            d.fill = WithAlpha(w.hasColor ? w.color : UIColor{}, n.alpha); d.source = n.w; m_draws.push_back(d); break;
        }
        case UIKind::ScrollView: {
            rect(n, r, tint(w, "panel"));
            if (s.maxScroll > 0 && r.h > 0) {
                float contentH = r.h + s.maxScroll, th2 = std::max(16.f * m_scale, r.h * r.h / contentH);
                float ty = r.y + (r.h - th2) * (s.scroll / s.maxScroll);
                UIDraw d; d.kind = UIDraw::Kind::Rect; d.r = {r.x + r.w - 6 * m_scale, ty, 4 * m_scale, th2};
                d.fill = WithAlpha(col("accent"), n.alpha); d.rounding = 2 * m_scale; d.source = n.w; m_draws.push_back(d);
            }
            break;
        }
        case UIKind::List: {
            rect(n, r, tint(w, "panel"));
            const auto& items = s.hasItems ? s.items : w.items;
            float rh = std::max(1.f, w.rowHeight * m_scale);
            float contentH = items.size() * rh;
            const_cast<UIWidgetState&>(m_state.at(w.id)).maxScroll = std::max(0.f, contentH - r.h);
            push(r);
            int sel = s.hasSelected ? s.selected : w.selected;
            for (size_t i = 0; i < items.size(); ++i) {
                float y = r.y + i * rh - s.scroll;
                if (y + rh < r.y || y > r.y + r.h) continue;
                UIRect row{r.x, y, r.w, rh};
                if ((int)i == sel) { UIDraw d; d.kind = UIDraw::Kind::Rect; d.r = row; d.fill = WithAlpha(col("accent"), n.alpha); d.source = n.w; m_draws.push_back(d); }
                UIRect tr{row.x + 6 * m_scale, row.y, row.w - 12 * m_scale, row.h};
                text(n, tr, items[i], txtc(w), 0);
            }
            pop();
            if (clipped) { push(curClip); }
            break;
        }
        case UIKind::InputField: {
            rect(n, r, col("field"));
            std::string t; GetText(w.id, t);
            bool focus = m_focus == w.id;
            UIRect tr{r.x + 6 * m_scale, r.y, r.w - 12 * m_scale, r.h};
            if (t.empty() && !focus) text(n, tr, w.placeholder, col("textMuted"), 0);
            else text(n, tr, t + (focus && std::fmod(m_time, 1.f) < 0.5f ? "|" : ""), txtc(w), 0);
            break;
        }
        case UIKind::Slider: {
            float v = w.value; GetValue(w.id, v);
            float range = w.maxValue - w.minValue, t = range != 0 ? (v - w.minValue) / range : 0;
            t = std::max(0.f, std::min(1.f, t));
            float th2 = std::max(4.f, r.h * 0.25f);
            UIRect track{r.x, r.y + (r.h - th2) * 0.5f, r.w, th2};
            rect(n, track, col("track"), false);
            UIRect fill{track.x, track.y, track.w * t, track.h};
            rect(n, fill, col("primary"), false);
            float hs = r.h * 0.8f;
            UIRect knob{r.x + r.w * t - hs * 0.5f, r.y + (r.h - hs) * 0.5f, hs, hs};
            rect(n, knob, s.pressed ? col("buttonDown") : col("accent"));
            break;
        }
        case UIKind::Checkbox: {
            bool c = w.checked; GetChecked(w.id, c);
            float bsz = std::min(r.h, 22.f * m_scale);
            UIRect box{r.x, r.y + (r.h - bsz) * 0.5f, bsz, bsz};
            rect(n, box, s.hover ? col("buttonHover") : col("field"));
            if (c) rect(n, {box.x + bsz * 0.25f, box.y + bsz * 0.25f, bsz * 0.5f, bsz * 0.5f}, col("primary"), false);
            std::string t; GetText(w.id, t);
            text(n, {box.x + bsz + 8 * m_scale, r.y, r.w - bsz - 8 * m_scale, r.h}, t, txtc(w), 0);
            break;
        }
        case UIKind::Dropdown: {
            rect(n, r, s.hover ? col("buttonHover") : col("field"));
            const auto& items = s.hasItems ? s.items : w.items;
            int sel = s.hasSelected ? s.selected : w.selected;
            std::string cur = (sel >= 0 && sel < (int)items.size()) ? items[sel] : w.text;
            text(n, {r.x + 6 * m_scale, r.y, r.w - 24 * m_scale, r.h}, cur, txtc(w), 0);
            text(n, {r.x + r.w - 22 * m_scale, r.y, 18 * m_scale, r.h}, s.dropOpen ? "^" : "v", col("textMuted"), 1);
            break;
        }
        case UIKind::ProgressBar: {
            float v = w.value; GetValue(w.id, v);
            float range = w.maxValue - w.minValue, t = range != 0 ? (v - w.minValue) / range : 0;
            t = std::max(0.f, std::min(1.f, t));
            rect(n, r, col("track"));
            if (t > 0) rect(n, {r.x, r.y, r.w * t, r.h}, tint(w, "primary"), false);
            break;
        }
        }
    }
    if (clipped) pop();
    // open dropdown popups last, unclipped
    for (const Node& n : m_nodes) {
        if (n.w->kind != UIKind::Dropdown) continue;
        auto it = m_state.find(n.w->id);
        if (it == m_state.end() || !it->second.dropOpen) continue;
        const auto& items = it->second.hasItems ? it->second.items : n.w->items;
        int sel = it->second.hasSelected ? it->second.selected : n.w->selected;
        for (size_t i = 0; i < items.size(); ++i) {
            UIRect row{n.rect.x, n.rect.y + n.rect.h * (i + 1), n.rect.w, n.rect.h};
            bool over = false; (void)over;
            UIDraw d; d.kind = UIDraw::Kind::Rect; d.r = row; d.fill = WithAlpha((int)i == sel ? col("accent") : col("panel"), n.alpha);
            d.border = WithAlpha(col("border"), n.alpha); d.borderSize = bs; d.source = n.w; m_draws.push_back(d);
            UIDraw t; t.kind = UIDraw::Kind::Text; t.r = {row.x + 6 * m_scale, row.y, row.w - 12 * m_scale, row.h};
            t.text = items[i]; t.fill = WithAlpha(col("text"), n.alpha); t.fontSize = n.fontSize; t.align = 0; t.source = n.w; m_draws.push_back(t);
        }
    }
}

} // namespace strata
