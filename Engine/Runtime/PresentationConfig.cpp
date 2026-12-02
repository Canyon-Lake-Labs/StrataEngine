// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/PresentationConfig.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace strata {

namespace {
struct EntryName { MenuEntryId id; const char* name; const char* label; };
const EntryName kEntries[] = {
    {MenuEntryId::Continue, "continue", "Continue"},
    {MenuEntryId::NewGame, "new_game", "New Game"},
    {MenuEntryId::LoadGame, "load_game", "Load Game"},
    {MenuEntryId::Chapters, "chapters", "Chapters"},
    {MenuEntryId::Settings, "settings", "Settings"},
    {MenuEntryId::Credits, "credits", "Credits"},
    {MenuEntryId::Quit, "quit", "Quit"},
};
float ClampF(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
} // namespace

const char* MenuEntryName(MenuEntryId id) {
    for (auto& e : kEntries) if (e.id == id) return e.name;
    return "";
}
const char* MenuEntryDefaultLabel(MenuEntryId id) {
    for (auto& e : kEntries) if (e.id == id) return e.label;
    return "";
}
bool MenuEntryFromName(const std::string& name, MenuEntryId& out) {
    for (auto& e : kEntries) if (name == e.name) { out = e.id; return true; }
    return false;
}

bool ParseHexColor(const std::string& s, float out[3]) {
    if (s.size() != 7 || s[0] != '#') return false;
    for (size_t i = 1; i < 7; ++i) if (!std::isxdigit((unsigned char)s[i])) return false;
    for (int c = 0; c < 3; ++c)
        out[c] = (float)std::strtol(s.substr(1 + c * 2, 2).c_str(), nullptr, 16) / 255.0f;
    return true;
}

// --- Splash -----------------------------------------------------------------
std::string SplashConfig::CopyrightLine() const {
    std::string out = copyright;
    const std::string key = "{year}";
    for (size_t p = out.find(key); p != std::string::npos; p = out.find(key, p + year.size()))
        out.replace(p, key.size(), year);
    return out;
}

void SplashConfig::Sanitize() {
    fadeIn = ClampF(fadeIn, 0.0f, 10.0f);
    hold = ClampF(hold, 0.0f, 30.0f);
    fadeOut = ClampF(fadeOut, 0.0f, 10.0f);
}

Json SplashConfig::ToJson() const {
    return Json{{"enabled", enabled}, {"fadeIn", fadeIn}, {"hold", hold}, {"fadeOut", fadeOut},
                {"skippable", skippable}, {"engineName", engineName}, {"tagline", tagline},
                {"copyright", copyright}, {"year", year}};
}

SplashConfig SplashConfig::FromJson(const Json& j) {
    SplashConfig s;
    if (!j.is_object()) return s;
    s.enabled = GetOr(j, "enabled", s.enabled);
    s.fadeIn = GetOr(j, "fadeIn", s.fadeIn);
    s.hold = GetOr(j, "hold", s.hold);
    s.fadeOut = GetOr(j, "fadeOut", s.fadeOut);
    s.skippable = GetOr(j, "skippable", s.skippable);
    s.engineName = GetOr(j, "engineName", s.engineName);
    s.tagline = GetOr(j, "tagline", s.tagline);
    if (s.tagline == "A Canyon Lake Labs Technology") s.tagline.clear();
    s.copyright = GetOr(j, "copyright", s.copyright);
    s.year = GetOr(j, "year", s.year);
    s.Sanitize();
    return s;
}

// --- Menu -------------------------------------------------------------------
MenuConfig::MenuConfig() : entries(DefaultEntries()) {}

std::vector<MenuEntryConfig> MenuConfig::DefaultEntries() {
    std::vector<MenuEntryConfig> v;
    for (auto& e : kEntries) { MenuEntryConfig c; c.id = e.id; v.push_back(c); }
    return v;
}

Json MenuConfig::ToJson() const {
    Json ent = Json::array();
    for (const auto& e : entries) ent.push_back(Json{{"id", MenuEntryName(e.id)}, {"label", e.label}, {"visible", e.visible}});
    Json ch = Json::array();
    for (const auto& c : chapters) ch.push_back(Json{{"label", c.label}, {"scene", c.scene}});
    Json cr = Json::array();
    for (const auto& s : credits) cr.push_back(Json{{"heading", s.heading}, {"lines", s.lines}});
    return Json{{"startWithMenu", startWithMenu}, {"backgroundScene", backgroundScene},
                {"backgroundCamera", backgroundCamera}, {"title", title}, {"subtitle", subtitle},
                {"accentColor", accentColor}, {"backgroundColor", backgroundColor}, {"music", music},
                {"musicVolume", musicVolume}, {"entries", ent}, {"chapters", ch}, {"credits", cr}};
}

MenuConfig MenuConfig::FromJson(const Json& j) {
    MenuConfig m;
    if (!j.is_object()) return m;
    m.startWithMenu = GetOr(j, "startWithMenu", m.startWithMenu);
    m.backgroundScene = GetOr<std::string>(j, "backgroundScene", "");
    m.backgroundCamera = GetOr<std::string>(j, "backgroundCamera", "");
    m.title = GetOr<std::string>(j, "title", "");
    m.subtitle = GetOr<std::string>(j, "subtitle", "");
    m.accentColor = GetOr<std::string>(j, "accentColor", m.accentColor);
    m.backgroundColor = GetOr<std::string>(j, "backgroundColor", m.backgroundColor);
    float tmp[3];
    if (!ParseHexColor(m.accentColor, tmp)) m.accentColor = MenuConfig().accentColor;
    if (!ParseHexColor(m.backgroundColor, tmp)) m.backgroundColor = MenuConfig().backgroundColor;
    m.music = GetOr<std::string>(j, "music", "");
    m.musicVolume = ClampF(GetOr(j, "musicVolume", m.musicVolume), 0.0f, 1.0f);

    auto arr = j.find("entries");
    if (arr != j.end() && arr->is_array()) {
        std::vector<MenuEntryConfig> parsed;
        for (const auto& e : *arr) {
            MenuEntryConfig c;
            if (!e.is_object() || !MenuEntryFromName(GetOr<std::string>(e, "id", ""), c.id)) continue;   // unknown ids (e.g. "addons") are dropped
            if (std::any_of(parsed.begin(), parsed.end(), [&](const MenuEntryConfig& p) { return p.id == c.id; })) continue;
            c.label = GetOr<std::string>(e, "label", "");
            c.visible = GetOr(e, "visible", true);
            parsed.push_back(c);
        }
        if (!parsed.empty()) m.entries = parsed;
    }
    auto chs = j.find("chapters");
    if (chs != j.end() && chs->is_array())
        for (const auto& c : *chs) {
            ChapterEntry ce{GetOr<std::string>(c, "label", ""), GetOr<std::string>(c, "scene", "")};
            if (!ce.scene.empty()) {
                if (ce.label.empty()) ce.label = ce.scene;
                m.chapters.push_back(ce);
            }
        }
    auto crs = j.find("credits");
    if (crs != j.end() && crs->is_array())
        for (const auto& s : *crs) {
            CreditsSection cs;
            cs.heading = GetOr<std::string>(s, "heading", "");
            auto ln = s.find("lines");
            if (ln != s.end() && ln->is_array())
                for (const auto& l : *ln) if (l.is_string()) cs.lines.push_back(l.get<std::string>());
            if (!cs.heading.empty() || !cs.lines.empty()) m.credits.push_back(cs);
        }
    return m;
}

Json PresentationConfig::ToJson() const {
    return Json{{"splash", splash.ToJson()}, {"menu", menu.ToJson()}};
}

PresentationConfig PresentationConfig::FromJson(const Json& j) {
    PresentationConfig p;
    if (!j.is_object()) return p;
    if (j.contains("splash")) p.splash = SplashConfig::FromJson(j["splash"]);
    if (j.contains("menu")) p.menu = MenuConfig::FromJson(j["menu"]);
    return p;
}

} // namespace strata

namespace strata {

float SplashAlphaAt(const SplashConfig& c, float t) {
    if (t < 0.0f || t >= c.Total()) return 0.0f;
    if (t < c.fadeIn) return c.fadeIn > 0.0f ? t / c.fadeIn : 1.0f;
    if (t < c.fadeIn + c.hold) return 1.0f;
    float u = t - c.fadeIn - c.hold;
    return c.fadeOut > 0.0f ? 1.0f - u / c.fadeOut : 0.0f;
}

std::vector<MenuEntryConfig> VisibleMenuEntries(const MenuConfig& c, bool hasSave, bool hasChapters) {
    std::vector<MenuEntryConfig> out;
    for (const auto& e : c.entries) {
        if (!e.visible) continue;
        if (e.id == MenuEntryId::Continue && !hasSave) continue;
        if (e.id == MenuEntryId::Chapters && !hasChapters) continue;
        out.push_back(e);
    }
    return out;
}

} // namespace strata
