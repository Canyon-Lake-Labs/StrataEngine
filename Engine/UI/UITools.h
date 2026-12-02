// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// UI logic (no GL, no ImGui): widget documents, anchors, layout groups, responsive
// breakpoints, themes, fonts, UI animations, event bindings and the runtime state machine
// that turns mouse/keyboard input into widget events and a draw list.
#pragma once

#include "Core/Json.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace strata {

enum class UIKind { Canvas, Panel, Container, Button, Text, Image, ScrollView, InputField,
                    Slider, Checkbox, Dropdown, ProgressBar, List };
enum class UILayout { None, Horizontal, Vertical, Grid };
enum class UIEase { Linear, EaseIn, EaseOut, EaseInOut };

const char* UIKindName(UIKind k);
bool UIKindFromName(const std::string& s, UIKind& out);
const char* UILayoutName(UILayout l);
const char* UIEaseName(UIEase e);
float UIApplyEase(UIEase e, float t);

struct UIColor { float r = 1, g = 1, b = 1, a = 1; };

// What a widget does when an event (click, change, submit, hover) fires.
//   emit   -> Events.emit(target, widgetId, value) in Lua
//   show / hide / toggle -> target widget id
//   play   -> target animation name
struct UIEventBinding { std::string event = "click", action = "emit", target; };

// Overrides applied while the canvas (logical) width is <= maxWidth.
struct UIBreakpoint {
    float maxWidth = 600;
    bool setVisible = false, visible = true;
    bool setLayout = false; UILayout layout = UILayout::Vertical;
    bool setColumns = false; int columns = 1;
    bool setFontSize = false; float fontSize = 14;
};

struct UIWidget {
    UIKind kind = UIKind::Panel;
    std::string id = "Widget";
    bool visible = true, interactable = true;
    // Rect (Unity-style): anchors are fractions of the parent; size is relative to the anchor rect.
    float anchorMinX = 0.5f, anchorMinY = 0.5f, anchorMaxX = 0.5f, anchorMaxY = 0.5f;
    float posX = 0, posY = 0, sizeX = 100, sizeY = 30, pivotX = 0.5f, pivotY = 0.5f;
    // Layout group (applies to children)
    UILayout layout = UILayout::None;
    float spacing = 6, padding = 8;
    int columns = 2;
    float cellW = 0, cellH = 0;          // grid cell size (0 = divide evenly)
    int childAlign = 1;                  // cross axis: 0 start, 1 center, 2 end (only for fixed-size children)
    // Layout item (used when the parent has a layout group)
    float prefW = 0, prefH = 0;          // 0 = fill (cross axis) / flex (main axis)
    float flex = 1;
    // Content
    std::string text, placeholder, image, font;
    float fontSize = 18;
    int textAlign = 1;                   // 0 left, 1 center, 2 right
    std::string style;                   // theme style override: "", "primary", "danger", "muted"
    bool hasColor = false; UIColor color;
    bool hasTextColor = false; UIColor textColor;
    float value = 0, minValue = 0, maxValue = 1;   // slider, progress bar
    bool checked = false;
    std::vector<std::string> items;      // dropdown options / list rows
    int selected = 0;
    float rowHeight = 28;                // list rows, scroll-view content
    float contentHeight = 0;             // scroll view (0 = fit children)
    std::vector<UIEventBinding> events;
    std::vector<UIBreakpoint> breakpoints;
    std::vector<UIWidget> children;
};

struct UITheme {
    std::string name = "Dark";
    std::map<std::string, UIColor> colors;   // see DefaultTheme for the keys
    float rounding = 4, borderSize = 1;
};
UITheme UIDefaultTheme(const std::string& name = "Dark");
UIColor UIThemeColor(const UITheme& t, const std::string& key);

struct UIFont { std::string name = "Default", path; float size = 18; bool bold = false; };

struct UIAnimation {
    std::string name = "Anim", widget, prop = "alpha";   // alpha, x, y, scale
    float from = 0, to = 1, duration = 0.3f, delay = 0;
    UIEase ease = UIEase::EaseOut;
    bool loop = false, pingPong = false;
    std::string trigger;                 // "", "show" (on load), "hover", "click"
};

struct UIDocument {
    std::string name = "UI";
    float refW = 1280, refH = 720;
    bool scaleWithScreen = true;
    float match = 0.5f;                  // 0 = match width, 1 = match height
    UIWidget root;                       // Canvas
    std::vector<UITheme> themes;
    int theme = 0;
    std::vector<UIFont> fonts;
    std::vector<UIAnimation> animations;
    UIDocument();
};

Json UIToJson(const UIDocument& d);
UIDocument UIFromJson(const Json& j);
bool UISave(const UIDocument& d, const std::string& path);
bool UILoad(const std::string& path, UIDocument& out, std::string* err = nullptr);

// Default properties for a freshly created widget of `kind`.
UIWidget UINewWidget(UIKind kind, const std::string& id);
UIWidget* UIFind(UIWidget& root, const std::string& id);
const UIWidget* UIFind(const UIWidget& root, const std::string& id);
UIWidget* UIFindParent(UIWidget& root, const UIWidget* child);
std::string UIUniqueId(const UIDocument& d, const std::string& base);
// Problems the designer should fix: duplicate ids, unknown animation targets, bad bindings.
std::vector<std::string> UIValidate(const UIDocument& d);

// --- Layout / draw list
struct UIRect { float x = 0, y = 0, w = 0, h = 0; bool Contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; } };

struct UIDraw {
    enum class Kind { Rect, Text, Image, ClipPush, ClipPop } kind = Kind::Rect;
    UIRect r;
    UIColor fill, border;
    float rounding = 0, borderSize = 0;
    std::string text, image, font;
    float fontSize = 18;
    int align = 1;
    const UIWidget* source = nullptr;
};

// Per-widget interaction and animated state, keyed by id.
struct UIWidgetState {
    bool hover = false, pressed = false, dropOpen = false;
    bool hasVisible = false, visible = true;
    bool hasText = false; std::string text;
    bool hasValue = false; float value = 0;
    bool hasChecked = false, checked = false;
    bool hasSelected = false; int selected = 0;
    std::vector<std::string> items; bool hasItems = false;
    float scroll = 0, maxScroll = 0;
    float animAlpha = 1, animX = 0, animY = 0, animScale = 1;
};

struct UIInput {
    float mx = -1, my = -1;
    bool down = false, pressed = false, released = false;
    float wheel = 0;
    std::string typed;
    bool backspace = false, enter = false;
};

struct UIFired { std::string widget, event, action, target; float value = 0; std::string text; };

class UIRuntime {
public:
    using Sink = std::function<void(const UIFired&)>;
    void SetDocument(const UIDocument& d);          // resets state, starts "show" animations
    const UIDocument& Doc() const { return m_doc; }
    UIDocument& Doc() { return m_doc; }
    void SetEmitSink(Sink s) { m_sink = std::move(s); }

    // Advances animations, processes `in` (screen pixels) and rebuilds the draw list.
    void Update(float dt, float screenW, float screenH, const UIInput& in);
    const std::vector<UIDraw>& Draws() const { return m_draws; }
    bool PointerOverUI() const { return m_overUI; }
    bool WantsTextInput() const { return !m_focus.empty(); }

    // Scripting / designer access (by widget id). Return false if the id is unknown.
    bool SetText(const std::string& id, const std::string& t);
    bool SetValue(const std::string& id, float v);
    bool SetChecked(const std::string& id, bool c);
    bool SetVisible(const std::string& id, bool v);
    bool SetItems(const std::string& id, const std::vector<std::string>& items);
    bool SetSelected(const std::string& id, int idx);
    bool GetText(const std::string& id, std::string& out) const;
    bool GetValue(const std::string& id, float& out) const;
    bool GetChecked(const std::string& id, bool& out) const;
    bool IsVisible(const std::string& id) const;
    bool Play(const std::string& animName);
    bool Fire(const std::string& id, const std::string& event);   // runs bindings as if the user did it
    int ActiveAnimations() const { return (int)m_active.size(); }
    // Resolved rect (screen pixels) of a widget from the last Update.
    bool RectOf(const std::string& id, UIRect& out) const;

private:
    struct Active { int anim = 0; float t = 0; bool rev = false; };
    struct Node { const UIWidget* w; UIRect rect; UIRect clip; bool hasClip; float alpha; float fontSize; float contentH; };
    UIWidgetState& St(const std::string& id) { return m_state[id]; }
    void Layout(const UIWidget& w, UIRect rect, const UIRect* clip, float alpha);
    void StartAnim(int idx, bool rev);
    const Node* HitTest(float x, float y) const;
    void Emit(const UIWidget& w, const std::string& event, float value, const std::string& text);
    void RunAction(const UIEventBinding& b, const UIWidget& w, float value, const std::string& text);
    void Interact(const UIInput& in);
    void BuildDraws();
    bool EffVisible(const UIWidget& w) const;

    UIDocument m_doc;
    std::map<std::string, UIWidgetState> m_state;
    std::vector<Active> m_active;
    std::vector<Node> m_nodes;
    std::vector<UIDraw> m_draws;
    std::string m_focus, m_capture;
    float m_cw = 1280, m_ch = 720, m_scale = 1;
    bool m_overUI = false;
    float m_time = 0;
    std::string m_hover;
    Sink m_sink;
};

} // namespace strata
