// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/PlayerShell.h"
#include "Core/UiFont.h"
#include "Audio/AudioSystem.h"
#include "Core/Log.h"
#include "Platform/Input.h"
#include "Platform/Window.h"
#include "Renderer/SceneRenderer.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

#ifndef STRATA_VERSION
#define STRATA_VERSION "dev"
#endif

namespace strata {

namespace {

ImU32 Col(const float c[3], float a) {
    return IM_COL32((int)(c[0] * 255), (int)(c[1] * 255), (int)(c[2] * 255), (int)(std::clamp(a, 0.0f, 1.0f) * 255));
}
ImU32 White(float a) { return IM_COL32(255, 255, 255, (int)(std::clamp(a, 0.0f, 1.0f) * 255)); }

float UiScale(int w, int h) { return std::clamp(std::min(w / 1280.0f, h / 720.0f), 0.6f, 2.5f); }

// Centered text; returns its width.
float TextC(ImDrawList* dl, float size, float cx, float y, ImU32 col, const std::string& s) {
    ImFont* f = ImGui::GetFont();
    ImVec2 sz = f->CalcTextSizeA(size, 1e9f, 0.0f, s.c_str());
    dl->AddText(f, size, ImVec2(cx - sz.x * 0.5f, y), col, s.c_str());
    return sz.x;
}

// Left-aligned text; returns its width.
float TextL(ImDrawList* dl, float size, float x, float y, ImU32 col, const std::string& s) {
    ImFont* f = ImGui::GetFont();
    ImVec2 sz = f->CalcTextSizeA(size, 1e9f, 0.0f, s.c_str());
    dl->AddText(f, size, ImVec2(x, y), col, s.c_str());
    return sz.x;
}

// The Strata mark (strata-mark.svg, 84x84 viewBox): two triangles. Drawn procedurally so no asset is needed.
void DrawMark(ImDrawList* dl, ImVec2 origin, float size, float alpha) {
    float k = size / 84.0f;
    auto P = [&](float x, float y) { return ImVec2(origin.x + x * k, origin.y + y * k); };
    dl->AddTriangleFilled(P(34.1f, 5.44f), P(81.09f, 18.03f), P(28.48f, 26.46f), IM_COL32(0xE5, 0x48, 0x4D, (int)(alpha * 255)));
    dl->AddTriangleFilled(P(4.54f, 40.95f), P(51.52f, 53.54f), P(57.16f, 32.52f), IM_COL32(0x2F, 0x6F, 0xED, (int)(alpha * 255)));
}

// Mark with each triangle offset by `sep` (fraction of size, along the red/blue approach axis), rotated
// by `angle` about the mark's centre and scaled by `scale`; centred on `c`.
void DrawMarkXf(ImDrawList* dl, ImVec2 c, float size, float scale, float angle, float sep, float alpha) {
    const float k = size / 84.0f * scale, cs = std::cos(angle), sn = std::sin(angle);
    const float mx = 42.8f, my = 29.5f;
    auto P = [&](float x, float y, float ox, float oy) {
        float dx = (x - mx + ox) * k, dy = (y - my + oy) * k;
        return ImVec2(c.x + dx * cs - dy * sn, c.y + dx * sn + dy * cs);
    };
    const int a = (int)(std::clamp(alpha, 0.0f, 1.0f) * 255);
    const float off = sep * 84.0f;
    dl->AddTriangleFilled(P(34.1f, 5.44f, off, -off), P(81.09f, 18.03f, off, -off), P(28.48f, 26.46f, off, -off), IM_COL32(0xE5, 0x48, 0x4D, a));
    dl->AddTriangleFilled(P(4.54f, 40.95f, -off, off), P(51.52f, 53.54f, -off, off), P(57.16f, 32.52f, -off, off), IM_COL32(0x2F, 0x6F, 0xED, a));
}

float EaseOut(float t) { t = std::clamp(t, 0.0f, 1.0f); return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }
float EaseInOut(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
float Seg(float t, float a, float b) { return std::clamp((t - a) / (b - a), 0.0f, 1.0f); }

bool AnyKeyOrClick() {
    if (ImGui::IsAnyMouseDown() || ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1)) return true;
    for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k) {
        if (k >= ImGuiKey_MouseLeft && k <= ImGuiKey_MouseWheelY) continue;
        if (k >= ImGuiKey_GamepadStart && k <= ImGuiKey_GamepadRStickDown) continue;
        if (ImGui::IsKeyPressed((ImGuiKey)k, false)) return true;
    }
    return false;
}

} // namespace

void PlayerShell::Init(Window* window, const PresentationConfig& cfg, const fs::Path& savesDir,
                       const std::string& projectName, const PlayerSettings& settings, const fs::Path& settingsFile) {
    m_window = window;
    m_cfg = cfg;
    m_savesDir = savesDir;
    m_projectName = projectName;
    m_settings = settings;
    m_settingsFile = settingsFile;
    ParseHexColor(cfg.menu.accentColor, m_accent);
    ParseHexColor(cfg.menu.backgroundColor, m_bg);
    RefreshSaves();
}

void PlayerShell::RefreshSaves() { m_saves = ListSaves(m_savesDir); }

void PlayerShell::BeginEngineIntro() { m_page = Page::EngineIntro; m_time = 0.0f; m_fadeOut = -1.0f; }

void PlayerShell::BeginSplash() { m_page = Page::Splash; m_time = 0.0f; m_fadeOut = -1.0f; }

void PlayerShell::BeginMenu() {
    RefreshSaves();
    m_page = Page::Main;
    m_time = 0.0f;
    m_selected = 0;
    m_fadeOut = -1.0f;
    m_fadeIn = 0.5f;
    if (m_window) m_window->SetCursorMode(0);
    StartMusic();
}

void PlayerShell::BeginPause() {
    m_prevCursorMode = m_window ? m_window->GetCursorMode() : 0;
    if (m_window) m_window->SetCursorMode(0);
    m_page = Page::Pause;
    m_selected = 0;
    m_time = 0.0f;
}

void PlayerShell::OnGameStarted() {
    StopMusic();
    m_page = Page::None;
    if (m_window) m_window->SetCursorMode(2);   // first-person look captures the pointer
    m_fadeOut = -1.0f;
    m_fadeIn = 0.6f;
}

void PlayerShell::ShowToast(const std::string& text, bool error) {
    m_toast = text; m_toastError = error; m_toastTime = error ? 6.0f : 2.5f;
    if (error) STRATA_ERROR("{}", text);
}

void PlayerShell::ApplySettingsToSystems() {
    if (m_window) {
        m_window->SetVSync(m_settings.vsync);
        if (m_settings.fullscreen != m_window->IsFullscreen()) m_window->SetFullscreen(m_settings.fullscreen);
        if (!m_settings.fullscreen && m_settings.windowWidth > 0) m_window->SetWindowedSize(m_settings.windowWidth, m_settings.windowHeight);
    }
    AudioSystem::Get().SetMasterVolume(m_settings.masterVolume);
    Input::SetMouseSensitivity(m_settings.mouseSensitivity);
}

void PlayerShell::SaveSettings() {
    m_settings.Clamp();
    std::string err;
    if (!SavePlayerSettings(m_settingsFile, m_settings, &err)) ShowToast("Could not save settings: " + err, true);
}

void PlayerShell::StartMusic() {
    if (m_musicPlaying || m_cfg.menu.music.empty()) return;
    if (!AudioSystem::Get().Available()) {
        if (!m_musicTried) STRATA_WARN("Menu music '{}' not played: no audio device", m_cfg.menu.music);
        m_musicTried = true;
        return;
    }
    m_music.clipPath = m_cfg.menu.music;
    m_music.volume = m_cfg.menu.musicVolume;
    m_music.loop = true;
    m_music.spatial = false;
    m_musicPlaying = AudioSystem::Get().Play(m_music, Vec3());
    if (!m_musicPlaying && !m_musicTried) STRATA_WARN("Menu music '{}' could not be played", m_cfg.menu.music);
    m_musicTried = true;
}

void PlayerShell::StopMusic() {
    if (m_musicPlaying) AudioSystem::Get().Stop(m_music);
    m_musicPlaying = false;
}

void PlayerShell::Commit(ShellEvents pending) { m_pendingEv = pending; m_fadeOut = 0.0f; }

ShellEvents PlayerShell::Draw(float dt, int w, int h) {
    ShellEvents ev;
    m_time += dt;
    m_clock += dt;
    ImGuiIO& io = ImGui::GetIO();
    if (Active()) io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    else io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
    if (m_musicPlaying) AudioSystem::Get().UpdateSource(m_music, Vec3());

    if (m_fadeOut >= 0.0f) {
        m_fadeOut += dt;
        if (m_fadeOut >= 0.45f) { ev = m_pendingEv; m_fadeOut = -1.0f; }
    } else {
        switch (m_page) {
            case Page::EngineIntro: DrawEngineIntro(w, h, ev); break;
            case Page::Splash: DrawSplash(dt, w, h, ev); break;
            case Page::Main: DrawMain(dt, w, h, ev); break;
            case Page::LoadGame: case Page::Chapters: case Page::Settings: case Page::Credits:
                DrawSubPage(dt, w, h, ev); break;
            case Page::Pause: DrawPause(w, h, ev); break;
            default: break;
        }
    }
    if (m_fadeOut >= 0.0f && (m_page == Page::Main || m_page == Page::LoadGame || m_page == Page::Chapters)) {}
    DrawToastAndFade(dt, w, h);
    return ev;
}

void PlayerShell::DrawToastAndFade(float dt, int w, int h) {
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    float s = UiScale(w, h);
    if (m_fadeOut >= 0.0f) dl->AddRectFilled(ImVec2(0, 0), ImVec2((float)w, (float)h), IM_COL32(0, 0, 0, (int)(std::min(1.0f, m_fadeOut / 0.45f) * 255)));
    else if (m_fadeIn > 0.0f) {
        dl->AddRectFilled(ImVec2(0, 0), ImVec2((float)w, (float)h), IM_COL32(0, 0, 0, (int)(std::min(1.0f, m_fadeIn / 0.5f) * 255)));
        m_fadeIn -= dt;
    }
    if (m_toastTime > 0.0f) {
        m_toastTime -= dt;
        float size = 18.0f * s;
        ImVec2 sz = ImGui::GetFont()->CalcTextSizeA(size, 1e9f, 0.0f, m_toast.c_str());
        float pad = 12.0f * s, x = w * 0.5f - sz.x * 0.5f, y = h - 70.0f * s;
        dl->AddRectFilled(ImVec2(x - pad, y - pad * 0.6f), ImVec2(x + sz.x + pad, y + sz.y + pad * 0.6f),
                          m_toastError ? IM_COL32(120, 20, 24, 230) : IM_COL32(20, 24, 32, 230), 6.0f * s);
        dl->AddText(ImGui::GetFont(), size, ImVec2(x, y), IM_COL32(255, 255, 255, 255), m_toast.c_str());
    }
}

// Engine intro (Valve-style): the two triangles of the mark fly together and connect, spin, then the
// logo zooms out and "STRATA SOURCE" appears with the copyright line at the bottom right.
void PlayerShell::DrawEngineIntro(int w, int h, ShellEvents& ev) {
    const float t = m_time, T = kEngineIntroSeconds;
    const float s = UiScale(w, h), W = (float)w, H = (float)h;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, 255));

    const float fade = std::min(Seg(t, 0.0f, 0.4f), 1.0f - Seg(t, T - 0.6f, T));
    const float approach = 1.0f - EaseOut(Seg(t, 0.2f, 1.6f));        // 1 = far apart, 0 = connected
    const float spin = EaseInOut(Seg(t, 1.8f, 3.8f));                 // two full turns, ends upright
    const float zoom = EaseInOut(Seg(t, 3.8f, 5.0f));                 // big -> small
    const float size = 96.0f * s;
    const float scale = (1.0f + 0.9f * spin) * (1.0f - zoom) + 0.9f * zoom;
    const float cy = H * 0.5f - zoom * H * 0.1f;
    const ImVec2 c(W * 0.5f, cy);

    // Flash where the triangles meet.
    float flash = 1.0f - Seg(t, 1.5f, 2.1f);
    if (t > 1.5f && flash > 0.0f) dl->AddCircleFilled(c, size * 1.4f * (1.0f - flash * 0.5f), IM_COL32(255, 255, 255, (int)(flash * 70 * fade)), 48);

    DrawMarkXf(dl, c, size, scale, spin * 4.0f * 3.14159265f, approach * 1.2f, fade);

    const float ta = EaseInOut(Seg(t, 4.5f, 5.4f)) * fade;
    if (ta > 0.0f) {
        if (ImFont* large = LargeUiFont()) ImGui::PushFont(large);
        TextC(dl, 44.0f * s, W * 0.5f, cy + 70.0f * s, White(ta), "STRATA SOURCE");
        if (LargeUiFont()) ImGui::PopFont();
    }
    const float ca = EaseInOut(Seg(t, 4.8f, 5.6f)) * fade;
    if (ca > 0.0f) {
        const char* line = "Copyright (C) All Rights Reserved! Canyon Lake Labs";
        ImFont* f = ImGui::GetFont();
        const float fs = 14.0f * s;
        ImVec2 sz = f->CalcTextSizeA(fs, 1e9f, 0.0f, line);
        dl->AddText(f, fs, ImVec2(W - sz.x - 24.0f * s, H - sz.y - 18.0f * s), White(ca * 0.7f), line);
    }
    if (t >= T || (t > 0.3f && AnyKeyOrClick())) ev.introFinished = true;
}

void PlayerShell::DrawSplash(float dt, int w, int h, ShellEvents& ev) {
    (void)dt;
    const SplashConfig& sc = m_cfg.splash;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    dl->AddRectFilled(ImVec2(0, 0), ImVec2((float)w, (float)h), IM_COL32(0, 0, 0, 255));
    float a = SplashAlphaAt(sc, m_time);
    float s = UiScale(w, h);
    float cx = w * 0.5f, cy = h * 0.5f;
    float mark = 96.0f * s;
    DrawMark(dl, ImVec2(cx - mark * 0.5f, cy - mark - 30.0f * s), mark, a);
    if (ImFont* large = LargeUiFont()) ImGui::PushFont(large);
    TextC(dl, 34.0f * s, cx, cy - 8.0f * s, White(a), sc.engineName);
    if (LargeUiFont()) ImGui::PopFont();
    TextC(dl, 16.0f * s, cx, cy + 42.0f * s, White(a * 0.75f), sc.tagline);
    TextC(dl, 14.0f * s, cx, h - 40.0f * s, White(a * 0.5f), sc.CopyrightLine());
    if (m_time >= sc.Total() || (sc.skippable && m_time > 0.15f && AnyKeyOrClick())) ev.splashFinished = true;
}

void PlayerShell::DrawMain(float dt, int w, int h, ShellEvents& ev) {
    (void)dt;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    float s = UiScale(w, h), W = (float)w, H = (float)h;
    float L = W * 0.08f;  // left margin of the menu column
    // Darken edges so text stays readable over any scene.
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, 150), IM_COL32(0, 0, 0, 150), IM_COL32(0, 0, 0, 40), IM_COL32(0, 0, 0, 40));
    dl->AddRectFilledMultiColor(ImVec2(0, H * 0.55f), ImVec2(W, H), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), Col(m_bg, 0.85f), Col(m_bg, 0.85f));
    // Drifting motes (purely decorative, deterministic from the clock).
    for (int i = 0; i < 48; ++i) {
        float seed = i * 12.9898f;
        float fx = std::fmod(std::sin(seed) * 43758.5453f + 100.0f, 1.0f); if (fx < 0) fx += 1.0f;
        float fy = std::fmod(std::sin(seed * 1.7f) * 24634.6345f + 100.0f, 1.0f); if (fy < 0) fy += 1.0f;
        float spd = 0.01f + 0.02f * std::fmod(fx * 7.0f, 1.0f);
        float y = std::fmod(fy - m_clock * spd + 10.0f, 1.0f);
        float x = fx + 0.012f * std::sin(m_clock * 0.4f + seed);
        float tw = 0.5f + 0.5f * std::sin(m_clock * 0.9f + seed);
        dl->AddCircleFilled(ImVec2(x * W, y * H), (1.2f + 1.6f * fy) * s, Col(m_accent, 0.10f + 0.25f * tw));
    }
    float intro = std::min(1.0f, m_time / 0.8f);
    // Branding
    float mark = 84.0f * s, pulse = 1.0f + 0.015f * std::sin(m_clock * 1.6f);
    float top = H * 0.10f;
    float ms = mark * pulse;
    DrawMark(dl, ImVec2(L, top - (ms - mark) * 0.5f), ms, intro);
    float ty = top + mark + 8.0f * s;
    const std::string title = m_cfg.menu.title.empty() ? m_projectName : m_cfg.menu.title;
    if (ImFont* large = LargeUiFont()) ImGui::PushFont(large);
    TextL(dl, 38.0f * s, L, ty, White(intro), title);
    if (LargeUiFont()) ImGui::PopFont();
    if (!m_cfg.menu.subtitle.empty()) TextL(dl, 16.0f * s, L, ty + 54.0f * s, Col(m_accent, intro * 0.95f), m_cfg.menu.subtitle);
    float ruleY = ty + 82.0f * s, ruleW = 180.0f * s * intro;
    dl->AddLine(ImVec2(L, ruleY), ImVec2(L + ruleW * 2.0f, ruleY), Col(m_accent, 0.6f), 2.0f);

    auto entries = VisibleMenuEntries(m_cfg.menu, NewestValidSave(m_saves) != nullptr,
                                      !m_cfg.menu.chapters.empty());
    if (entries.empty()) return;
    m_selected = std::clamp(m_selected, 0, (int)entries.size() - 1);
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_S)) m_selected = (m_selected + 1) % (int)entries.size();
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_W)) m_selected = (m_selected + (int)entries.size() - 1) % (int)entries.size();
    bool activate = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter) || ImGui::IsKeyPressed(ImGuiKey_Space);

    float bw = 340.0f * s, bh = 46.0f * s, gap = 8.0f * s;
    float y0 = std::max(ruleY + 36.0f * s, H * 0.46f);
    if (y0 + entries.size() * (bh + gap) > H - 40.0f * s) y0 = std::max(ruleY + 12.0f * s, H - 40.0f * s - entries.size() * (bh + gap));
    ImVec2 mouse = ImGui::GetIO().MousePos;
    bool mouseMoved = ImGui::GetIO().MouseDelta.x != 0 || ImGui::GetIO().MouseDelta.y != 0;
    int clicked = -1;
    for (int i = 0; i < (int)entries.size(); ++i) {
        float slide = std::clamp((m_time - 0.25f - i * 0.05f) / 0.35f, 0.0f, 1.0f);
        float a = slide, x0 = L - (1.0f - slide) * 40.0f * s, y = y0 + i * (bh + gap);
        ImVec2 p0(x0, y), p1(x0 + bw, y + bh);
        bool hover = mouse.x >= p0.x && mouse.x <= p1.x && mouse.y >= p0.y && mouse.y <= p1.y && slide > 0.9f;
        if (hover && mouseMoved) m_selected = i;
        bool sel = (m_selected == i);
        if (sel) {
            dl->AddRectFilled(p0, p1, Col(m_accent, 0.16f * a), 4.0f * s);
            dl->AddRectFilled(p0, ImVec2(p0.x + 4.0f * s, p1.y), Col(m_accent, a), 2.0f * s);
        }
        const std::string label = entries[i].label.empty() ? MenuEntryDefaultLabel(entries[i].id) : entries[i].label;
        ImFont* f = ImGui::GetFont();
        float size = 18.0f * s;
        ImVec2 tsz = f->CalcTextSizeA(size, 1e9f, 0.0f, label.c_str());
        dl->AddText(f, size, ImVec2(x0 + 18.0f * s + (sel ? 4.0f * s : 0.0f), y + (bh - tsz.y) * 0.5f),
                    sel ? White(a) : White(a * 0.62f), label.c_str());
        if (hover && ImGui::IsMouseClicked(0)) clicked = i;
    }
    if (activate) clicked = m_selected;
    TextL(dl, 12.0f * s, L, H - 26.0f * s, White(0.35f * intro),
          std::string(m_cfg.splash.engineName) + " " STRATA_VERSION "  -  " + m_cfg.splash.tagline);

    if (clicked >= 0) {
        m_selected = clicked;
        switch (entries[clicked].id) {
            case MenuEntryId::Continue: { ShellEvents e; e.continueGame = true; Commit(e); break; }
            case MenuEntryId::NewGame: { ShellEvents e; e.newGame = true; Commit(e); break; }
            case MenuEntryId::LoadGame: RefreshSaves(); m_confirmDelete = -1; m_page = Page::LoadGame; m_selected = 0; break;
            case MenuEntryId::Chapters: m_page = Page::Chapters; break;
            case MenuEntryId::Settings: m_returnPage = Page::Main; m_page = Page::Settings; break;
            case MenuEntryId::Credits: m_page = Page::Credits; break;
            case MenuEntryId::Quit: ev.quit = true; break;
        }
    }
}

void PlayerShell::DrawPause(int w, int h, ShellEvents& ev) {
    float s = UiScale(w, h), W = (float)w, H = (float)h;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, 160));
    float cx = W * 0.5f;
    TextC(dl, 40.0f * s, cx, H * 0.18f, White(1), "PAUSED");
    struct Item { const char* label; int id; };
    std::vector<Item> items = {{"Resume", 0}, {"Save Game", 1}, {"Settings", 2}};
    if (m_cfg.menu.startWithMenu) items.push_back({"Main Menu", 3});
    items.push_back({"Quit", 4});
    m_selected = std::clamp(m_selected, 0, (int)items.size() - 1);
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_S)) m_selected = (m_selected + 1) % (int)items.size();
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_W)) m_selected = (m_selected + (int)items.size() - 1) % (int)items.size();
    bool activate = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
    float bw = 300.0f * s, bh = 44.0f * s, gap = 8.0f * s, y0 = H * 0.32f;
    ImVec2 mouse = ImGui::GetIO().MousePos;
    bool moved = ImGui::GetIO().MouseDelta.x != 0 || ImGui::GetIO().MouseDelta.y != 0;
    int clicked = -1;
    for (int i = 0; i < (int)items.size(); ++i) {
        ImVec2 p0(cx - bw * 0.5f, y0 + i * (bh + gap)), p1(p0.x + bw, p0.y + bh);
        bool hover = mouse.x >= p0.x && mouse.x <= p1.x && mouse.y >= p0.y && mouse.y <= p1.y;
        if (hover && moved) m_selected = i;
        bool sel = m_selected == i;
        if (sel) { dl->AddRectFilled(p0, p1, Col(m_accent, 0.2f), 4.0f * s); dl->AddRectFilled(p0, ImVec2(p0.x + 4.0f * s, p1.y), Col(m_accent, 1), 2.0f * s); }
        TextC(dl, 22.0f * s, cx, p0.y + 9.0f * s, sel ? White(1) : White(0.65f), items[i].label);
        if (hover && ImGui::IsMouseClicked(0)) clicked = i;
    }
    if (activate) clicked = m_selected;
    if (m_time > 0.2f && ImGui::IsKeyPressed(ImGuiKey_Escape)) { ev.resume = true; }
    if (clicked >= 0) {
        switch (items[clicked].id) {
            case 0: ev.resume = true; break;
            case 1: ev.saveGame = true; break;
            case 2: m_returnPage = Page::Pause; m_page = Page::Settings; break;
            case 3: ev.returnToMenu = true; break;
            case 4: ev.quit = true; break;
        }
    }
    if (ev.resume) { m_page = Page::None; if (m_window) m_window->SetCursorMode(m_prevCursorMode); }
}

void PlayerShell::DrawSubPage(float dt, int w, int h, ShellEvents& ev) {
    (void)dt;
    float s = UiScale(w, h), W = (float)w, H = (float)h;
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    bg->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, 175));

    const char* title = m_page == Page::LoadGame ? "LOAD GAME" : m_page == Page::Chapters ? "CHAPTERS"
                      : m_page == Page::Settings ? "SETTINGS" : "ABOUT";
    TextC(bg, 36.0f * s, W * 0.5f, H * 0.07f, White(1), title);

    float pw = std::min(W - 40.0f, 720.0f * s), ph = H * 0.68f;
    ImGui::SetNextWindowPos(ImVec2(W * 0.5f, H * 0.17f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(pw, ph));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.05f, 0.07f, 0.88f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(m_accent[0], m_accent[1], m_accent[2], 0.25f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(m_accent[0], m_accent[1], m_accent[2], 0.55f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(m_accent[0], m_accent[1], m_accent[2], 0.8f));
    ImGui::PushStyleColor(ImGuiCol_CheckMark, ImVec4(m_accent[0], m_accent[1], m_accent[2], 1));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(m_accent[0], m_accent[1], m_accent[2], 1));
    ImGui::PushStyleColor(ImGuiCol_NavHighlight, ImVec4(m_accent[0], m_accent[1], m_accent[2], 1));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20.0f * s, 16.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f * s, 8.0f * s));
    ImGui::Begin("##shellpage", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImGui::SetWindowFontScale(std::max(1.0f, s));
    ImGui::SetNextWindowFocus();
    float footer = 44.0f * s;
    ImGui::BeginChild("##content", ImVec2(0, ph - footer - 40.0f * s), false);
    switch (m_page) {
        case Page::LoadGame: DrawLoadGame(); break;
        case Page::Chapters: DrawChapters(ev); break;
        case Page::Settings: DrawSettings(); break;
        default: DrawCredits(); break;
    }
    ImGui::EndChild();
    bool back = ImGui::Button("Back", ImVec2(140.0f * s, 34.0f * s));
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(7);
    if (m_confirmDelete < 0 && (back || ImGui::IsKeyPressed(ImGuiKey_Escape))) {
        if (m_page == Page::Settings) SaveSettings();
        m_page = (m_page == Page::Settings) ? m_returnPage : Page::Main;
        if (m_page == Page::Pause) m_time = 0.0f;
    }
    if (m_page == Page::Main) m_time = std::max(m_time, 1.0f);
}

void PlayerShell::DrawLoadGame() {
    if (m_saves.empty()) { ImGui::TextDisabled("No saved games yet."); return; }
    int loadIdx = -1, delIdx = -1;
    for (int i = 0; i < (int)m_saves.size(); ++i) {
        const SaveInfo& si = m_saves[i];
        ImGui::PushID(i);
        ImGui::BeginGroup();
        if (si.valid) {
            ImGui::TextUnformatted(si.name.c_str());
            ImGui::TextDisabled("%s%s%s", FormatSaveTimestamp(si.timestamp).c_str(), si.sceneName.empty() ? "" : "  -  ", si.sceneName.c_str());
        } else {
            ImGui::TextColored(ImVec4(0.9f, 0.4f, 0.4f, 1), "%s (unreadable)", si.stem.c_str());
            ImGui::TextDisabled("%s", si.error.c_str());
        }
        ImGui::EndGroup();
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 190.0f * std::max(1.0f, ImGui::GetFontSize() / 16.0f) + ImGui::GetCursorPosX());
        if (m_confirmDelete == i) {
            if (ImGui::Button("Confirm delete")) delIdx = i;
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) m_confirmDelete = -1;
        } else {
            if (si.valid) { if (ImGui::Button("Load")) loadIdx = i; ImGui::SameLine(); }
            if (ImGui::Button("Delete")) m_confirmDelete = i;
        }
        ImGui::Separator();
        ImGui::PopID();
    }
    if (delIdx >= 0) {
        std::string err;
        if (DeleteSave(m_saves[delIdx].path, &err)) ShowToast("Deleted " + m_saves[delIdx].name, false);
        else ShowToast("Delete failed: " + err, true);
        m_confirmDelete = -1;
        RefreshSaves();
    }
    if (loadIdx >= 0) { ShellEvents e; e.loadSavePath = m_saves[loadIdx].path.string(); Commit(e); }
}

void PlayerShell::DrawChapters(ShellEvents&) {
    for (const auto& c : m_cfg.menu.chapters) {
        if (ImGui::Button(c.label.c_str(), ImVec2(-1, 0))) { ShellEvents e; e.chapterScene = c.scene; Commit(e); }
    }
}

void PlayerShell::DrawSettings() {
    bool changed = false, sys = false;
    ImGui::TextDisabled("Graphics");
    static const char* qualityNames[] = {"Very Low", "Low", "Medium", "High", "Ultra", "Custom"};
    int quality = m_settings.quality < 0 ? 5 : std::max(0, std::min(4, m_settings.quality));
    if (ImGui::Combo("Quality preset", &quality, qualityNames, 6)) {
        if (quality == 5) m_settings.quality = -1;   // custom: keep the individual settings
        else m_settings.ApplyQualityPreset(quality);
        changed = true;
    }
    bool shadowToggles = false;
    shadowToggles |= ImGui::Checkbox("Shadows", &m_settings.shadows);
    shadowToggles |= ImGui::Checkbox("Bloom", &m_settings.bloom);
    shadowToggles |= ImGui::Checkbox("FXAA anti-aliasing", &m_settings.fxaa);
    shadowToggles |= ImGui::Checkbox("Ambient occlusion (SSAO)", &m_settings.ssao);
    shadowToggles |= ImGui::Checkbox("Fog", &m_settings.fog);
    static const int resolutions[] = {512, 1024, 2048, 4096};
    int resIndex = 2;
    for (int i = 0; i < 4; ++i) if (resolutions[i] == m_settings.shadowResolution) resIndex = i;
    if (ImGui::Combo("Shadow resolution", &resIndex, "512\0""1024\0""2048\0""4096\0")) {
        m_settings.shadowResolution = resolutions[resIndex];
        shadowToggles = true;
    }
    shadowToggles |= ImGui::Checkbox("Soft shadows", &m_settings.softShadows);
    if (shadowToggles) { m_settings.quality = -1; changed = true; }
    ImGui::Spacing();
    ImGui::TextDisabled("Display");
    sys |= ImGui::Checkbox("Fullscreen", &m_settings.fullscreen);
    sys |= ImGui::Checkbox("VSync", &m_settings.vsync);
    if (!m_settings.fullscreen) {
        static const int sizes[][2] = {{0, 0}, {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}};
        int cur = 0;
        for (int i = 1; i < 5; ++i) if (sizes[i][0] == m_settings.windowWidth && sizes[i][1] == m_settings.windowHeight) cur = i;
        char curLabel[32];
        if (cur == 0) std::snprintf(curLabel, sizeof curLabel, "Current size");
        else std::snprintf(curLabel, sizeof curLabel, "%dx%d", sizes[cur][0], sizes[cur][1]);
        if (ImGui::BeginCombo("Window size", curLabel)) {
            for (int i = 0; i < 5; ++i) {
                char l[32];
                if (i == 0) std::snprintf(l, sizeof l, "Current size"); else std::snprintf(l, sizeof l, "%dx%d", sizes[i][0], sizes[i][1]);
                if (ImGui::Selectable(l, i == cur)) { m_settings.windowWidth = sizes[i][0]; m_settings.windowHeight = sizes[i][1]; sys = true; }
            }
            ImGui::EndCombo();
        }
    }
    ImGui::Spacing();
    ImGui::TextDisabled("Input / Audio");
    sys |= ImGui::SliderFloat("Mouse sensitivity", &m_settings.mouseSensitivity, 0.1f, 4.0f, "%.2f");
    if (AudioSystem::Get().Available())
        sys |= ImGui::SliderFloat("Master volume", &m_settings.masterVolume, 0.0f, 1.0f, "%.2f");
    if (changed || sys) {
        m_settings.Clamp();
        if (sys) ApplySettingsToSystems();
    }
}

void PlayerShell::DrawCredits() {
    const auto& sp = m_cfg.splash;
    ImGui::TextUnformatted(sp.engineName.c_str());
    ImGui::TextDisabled("Version %s  (%s build)", STRATA_VERSION,
#ifdef NDEBUG
        "Release"
#else
        "Debug"
#endif
    );
    ImGui::Spacing();
    ImGui::TextWrapped("%s", sp.tagline.c_str());
    ImGui::TextWrapped("%s", sp.CopyrightLine().c_str());
    ImGui::Spacing();
    ImGui::TextWrapped("Strata Engine includes third-party open-source software (for example GLFW, Dear ImGui, "
                       "stb and nlohmann/json). Their licenses are listed in THIRD-PARTY-LICENSES.md, shipped with the engine.");
    for (const auto& sec : m_cfg.menu.credits) {
        ImGui::Separator();
        if (!sec.heading.empty()) ImGui::TextColored(ImVec4(m_accent[0], m_accent[1], m_accent[2], 1), "%s", sec.heading.c_str());
        for (const auto& l : sec.lines) ImGui::TextWrapped("%s", l.c_str());
    }
}

} // namespace strata
