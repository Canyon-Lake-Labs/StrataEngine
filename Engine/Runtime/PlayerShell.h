// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Components/Component.h"
#include "Runtime/PlayerSettings.h"
#include "Runtime/PresentationConfig.h"
#include "Runtime/SaveGame.h"
#include <string>
#include <vector>

namespace strata {

class Window;

// What the player loop must do after a shell frame.
struct ShellEvents {
    bool newGame = false;
    bool continueGame = false;        // load the newest valid save
    std::string loadSavePath;         // load this specific save
    std::string chapterScene;         // load this chapter scene
    bool quit = false;
    bool resume = false;              // pause overlay closed
    bool returnToMenu = false;
    bool saveGame = false;            // pause overlay "Save Game"
    bool splashFinished = false;
    bool introFinished = false;       // engine intro (Strata Source) done or skipped
};

// Standalone-player presentation: splash, main menu, load/chapters/settings/credits pages and the
// in-game pause overlay. Draws with Dear ImGui and reads input through ImGui (gameplay Input is
// blocked while a page is open). The menu background is rendered by the caller via SceneRenderer.
class PlayerShell {
public:
    enum class Page { None, EngineIntro, Splash, Main, LoadGame, Chapters, Settings, Credits, Pause };

    void Init(Window* window, const PresentationConfig& cfg, const fs::Path& savesDir,
              const std::string& projectName, const PlayerSettings& settings, const fs::Path& settingsFile);
    void BeginEngineIntro();                      // Strata Source intro, shown before the project splash
    void BeginSplash();
    void BeginMenu();
    void BeginPause();
    void OnGameStarted();                         // fade in from black
    void ShowToast(const std::string& text, bool error);
    void RefreshSaves();

    static constexpr float kEngineIntroSeconds = 7.0f;
    Page CurrentPage() const { return m_page; }
    bool Active() const { return m_page != Page::None; }
    bool MenuBackgroundVisible() const { return m_page != Page::None && m_page != Page::Splash && m_page != Page::EngineIntro && m_page != Page::Pause; }
    const PlayerSettings& Settings() const { return m_settings; }
    void ApplySettingsToSystems();                // window / audio / input parts

    // Call between ImGui::NewFrame() and ImGui::Render().
    ShellEvents Draw(float dt, int width, int height);

private:
    void DrawEngineIntro(int w, int h, ShellEvents& ev);
    void DrawSplash(float dt, int w, int h, ShellEvents& ev);
    void DrawMain(float dt, int w, int h, ShellEvents& ev);
    void DrawSubPage(float dt, int w, int h, ShellEvents& ev);
    void DrawPause(int w, int h, ShellEvents& ev);
    void DrawLoadGame();
    void DrawChapters(ShellEvents& ev);
    void DrawSettings();
    void DrawCredits();
    void DrawToastAndFade(float dt, int w, int h);
    void Commit(ShellEvents pending);             // start fade-out before emitting a game-start event
    void StartMusic();
    void StopMusic();
    void SaveSettings();

    Window* m_window = nullptr;
    PresentationConfig m_cfg;
    fs::Path m_savesDir, m_settingsFile;
    std::string m_projectName;
    PlayerSettings m_settings;
    std::vector<SaveInfo> m_saves;

    Page m_page = Page::None;
    Page m_returnPage = Page::Main;
    float m_time = 0.0f;              // seconds on the current page
    float m_clock = 0.0f;             // always running (animation)
    int m_selected = 0;
    int m_confirmDelete = -1;
    float m_fadeOut = -1.0f;          // >=0 while fading to black before starting the game
    ShellEvents m_pendingEv;
    float m_fadeIn = 0.0f;            // remaining seconds of fade from black
    int m_prevCursorMode = 0;
    std::string m_toast;
    bool m_toastError = false;
    float m_toastTime = 0.0f;
    AudioSource m_music;
    bool m_musicPlaying = false;
    bool m_musicTried = false;
    float m_accent[3] = {0.91f, 0.45f, 0.17f};
    float m_bg[3] = {0.03f, 0.04f, 0.06f};
};

} // namespace strata
