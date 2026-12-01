// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Json.h"
#include <string>
#include <vector>

namespace strata {

// Standalone-player startup splash. Editor never reads this.
struct SplashConfig {
    bool enabled = true;
    float fadeIn = 0.8f;      // seconds
    float hold = 1.6f;
    float fadeOut = 0.8f;
    bool skippable = true;
    std::string engineName = "STRATA ENGINE";
    std::string tagline = "A Canyon Lake Labs Technology";
    std::string copyright = "Copyright (c) {year} Canyon Lake Labs";
    std::string year = "2026";

    float Total() const { return fadeIn + hold + fadeOut; }
    std::string CopyrightLine() const;   // copyright with {year} substituted
    void Sanitize();                     // clamps durations to sane ranges
    Json ToJson() const;
    static SplashConfig FromJson(const Json& j);
};

// Ids the standalone main menu understands. "addons" is intentionally absent:
// there is no add-on system yet, so it can never be shown.
enum class MenuEntryId { Continue, NewGame, LoadGame, Chapters, Settings, Credits, Quit };
const char* MenuEntryName(MenuEntryId id);                 // "continue", "new_game", ...
bool MenuEntryFromName(const std::string& name, MenuEntryId& out);
const char* MenuEntryDefaultLabel(MenuEntryId id);

struct MenuEntryConfig {
    MenuEntryId id = MenuEntryId::NewGame;
    std::string label;       // empty = default label
    bool visible = true;
};

struct ChapterEntry {
    std::string label;
    std::string scene;       // project-relative .strscene
};

struct CreditsSection {
    std::string heading;
    std::vector<std::string> lines;
};

struct MenuConfig {
    bool startWithMenu = true;
    std::string backgroundScene;     // empty = project start scene
    std::string backgroundCamera;    // object name; empty = scene primary camera
    std::string title;               // empty = project name
    std::string subtitle;            // empty = "Powered by Strata Engine"
    std::string accentColor = "#E8742A";
    std::string backgroundColor = "#080A0F";
    std::string music;               // project-relative audio file; empty = none
    float musicVolume = 0.6f;
    std::vector<MenuEntryConfig> entries;   // order + labels + visibility
    std::vector<ChapterEntry> chapters;     // empty = fall back to the scene MenuComponent chapters
    std::vector<CreditsSection> credits;

    MenuConfig();                    // fills default entries
    static std::vector<MenuEntryConfig> DefaultEntries();
    Json ToJson() const;
    static MenuConfig FromJson(const Json& j);
};

struct PresentationConfig {
    SplashConfig splash;
    MenuConfig menu;
    Json ToJson() const;
    static PresentationConfig FromJson(const Json& j);   // missing/invalid keys fall back to defaults
};

// "#RRGGBB" -> 0..1 floats. Returns false (leaving out untouched) on malformed input.
// Splash opacity at time t seconds (fade in, hold, fade out); 0 outside [0, Total()].
float SplashAlphaAt(const SplashConfig& c, float t);

// Menu entries to show, in configured order. Continue needs a valid save; Chapters needs chapters.
std::vector<MenuEntryConfig> VisibleMenuEntries(const MenuConfig& c, bool hasSave, bool hasChapters);

bool ParseHexColor(const std::string& s, float out[3]);

} // namespace strata
