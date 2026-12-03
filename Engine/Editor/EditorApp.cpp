// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Editor entry: window/GL/ImGui setup, main loop, dockspace, misc panels, native dialogs.
#include "Editor/EditorApp.h"
#include <chrono>
#include "Editor/EditorPrefs.h"
#include "Editor/EditorWorkspace.h"
#include "Audio/AudioSystem.h"
#include "Core/Log.h"
#include "Core/Time.h"
#include "Core/UiFont.h"
#include "Platform/Input.h"
#include <glad/gl.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#include <imgui_internal.h>
#endif
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "third_party/stb/stb_image_write.h"
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#if defined(_WIN32)
#include <windows.h>
#include <commdlg.h>
#include <objbase.h>
#include <shlobj.h>
#endif

namespace strata {

#if !defined(_WIN32)
namespace {
std::string RunCapture(const std::string& cmd) {
    std::string out;
    FILE* p = popen(cmd.c_str(), "r");
    if (!p) return out;
    char buf[512];
    while (fgets(buf, sizeof(buf), p)) out += buf;
    pclose(p);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return out;
}
bool HaveTool(const char* name) {
    return std::system((std::string("command -v ") + name + " >/dev/null 2>&1").c_str()) == 0;
}
} // namespace
#endif

bool EditorApp::NativeDialogAvailable() {
#if defined(_WIN32)
    return true;
#elif defined(__EMSCRIPTEN__)
    return false;   // no native dialogs in the browser; paths are typed in the UI
#else
    static int cached = -1;
    if (cached < 0) cached = (HaveTool("zenity") || HaveTool("kdialog")) ? 1 : 0;
    return cached == 1;
#endif
}

std::string EditorApp::NativeDialog(bool save, bool folder, const std::string& title) {
#if defined(_WIN32)
    auto widen = [](const std::string& text) {
        if (text.empty()) return std::wstring();
        int n = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0);
        std::wstring out((size_t)n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), out.data(), n);
        return out;
    };
    auto narrow = [](const wchar_t* text) {
        if (!text || !*text) return std::string();
        int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
        if (n <= 1) return std::string();
        std::string out((size_t)n - 1, '\0');
        WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), n, nullptr, nullptr);
        return out;
    };
    if (folder) {
        bool comReady = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
        wchar_t path[MAX_PATH] = {};
        BROWSEINFOW bi{};
        std::wstring wtitle = widen(title);
        bi.lpszTitle = wtitle.c_str();
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        LPITEMIDLIST id = SHBrowseForFolderW(&bi);
        bool ok = id && SHGetPathFromIDListW(id, path) != FALSE;
        if (id) CoTaskMemFree(id);
        if (comReady) CoUninitialize();
        return ok ? narrow(path) : std::string();
    }
    wchar_t path[MAX_PATH] = {};
    std::wstring wtitle = widen(title);
    const wchar_t* filter = L"Strata Project (*.strataproj)\0*.strataproj\0All Files (*.*)\0*.*\0\0";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = wtitle.c_str();
    ofn.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
    if (save) ofn.Flags |= OFN_OVERWRITEPROMPT;
    BOOL ok = save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    return ok ? narrow(path) : std::string();
#else
    if (!NativeDialogAvailable()) { STRATA_WARN("No native file dialog available"); return ""; }
#ifdef __EMSCRIPTEN__
    return "";
#else
    std::string cmd;
    if (HaveTool("zenity")) {
        cmd = "zenity --file-selection --title='" + title + "'";
        if (folder) cmd += " --directory";
        if (save) cmd += " --save --confirm-overwrite";
    } else {
        cmd = "kdialog --title '" + title + "' ";
        cmd += folder ? "--getexistingdirectory ." : save ? "--getsavefilename ." : "--getopenfilename .";
    }
    return RunCapture(cmd + " 2>/dev/null");
#endif
#endif
}

void EditorApp::SetupDockspace() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    float top = 34.0f; // toolbar
    ImGui::SetNextWindowPos({vp->WorkPos.x, vp->WorkPos.y + top});
    ImGui::SetNextWindowSize({vp->WorkSize.x, vp->WorkSize.y - top});
    ImGui::SetNextWindowViewport(vp->ID);
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking |
                          ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
                          ImGuiWindowFlags_NoBackground;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::Begin("##dockhost", nullptr, fl);
    ImGui::PopStyleVar();
    ImGuiID id = ImGui::GetID("StrataDock");
    if (resetLayoutNext) { ImGui::DockBuilderRemoveNode(id); resetLayoutNext = false; }
    if (!ImGui::DockBuilderGetNode(id)) {
        const WorkspacePreset* wp = FindWorkspacePreset(pendingPreset.empty() ? activeWorkspace : pendingPreset);
        if (!wp) wp = FindWorkspacePreset("General");
        pendingPreset.clear();
        ImGui::DockBuilderRemoveNode(id);
        ImGui::DockBuilderAddNode(id, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(id, {vp->WorkSize.x, vp->WorkSize.y - top});
        ImGuiID main = id, left, right, bottom;
        left = wp->left > 0 ? ImGui::DockBuilderSplitNode(main, ImGuiDir_Left, wp->left, nullptr, &main) : 0;
        right = wp->right > 0 ? ImGui::DockBuilderSplitNode(main, ImGuiDir_Right, wp->right, nullptr, &main) : 0;
        bottom = wp->bottom > 0 ? ImGui::DockBuilderSplitNode(main, ImGuiDir_Down, wp->bottom, nullptr, &main) : 0;
        // Panels a preset hides still get a home, so showing them later from Window works.
        if (!left) left = ImGui::DockBuilderSplitNode(main, ImGuiDir_Left, 0.20f, nullptr, &main);
        if (!right) right = ImGui::DockBuilderSplitNode(main, ImGuiDir_Right, 0.26f, nullptr, &main);
        if (!bottom) bottom = ImGui::DockBuilderSplitNode(main, ImGuiDir_Down, 0.28f, nullptr, &main);
        ImGui::DockBuilderDockWindow("Hierarchy", left);
        ImGui::DockBuilderDockWindow("Inspector", right);
        ImGui::DockBuilderDockWindow("Project Browser", bottom);
        ImGui::DockBuilderDockWindow("Console", bottom);
        ImGui::DockBuilderDockWindow("Output", bottom);
        ImGui::DockBuilderDockWindow("Profiler", bottom);
        ImGui::DockBuilderDockWindow("Build Log", bottom);
        ImGui::DockBuilderDockWindow("Viewport", main);
        ImGui::DockBuilderFinish(id);
    }
    ImGui::DockSpace(id, {0, 0}, ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::End();
}

void EditorApp::DrawMisc() {
    DrawProjectSettings();
    if (showAbout) {
        ImGui::OpenPopup("About Strata Engine");
        showAbout = false;
    }
    if (ImGui::BeginPopupModal("About Strata Engine", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Strata Engine %s", STRATA_VERSION);
        ImGui::TextUnformatted("Canyon Lake Labs - original code under CLL Derivative-AfterLicense 1.0");
        ImGui::TextDisabled("Uses GLFW, Dear ImGui, Lua, glad, stb, dr_libs, nlohmann/json.");
        ImGui::TextDisabled("See THIRD-PARTY-LICENSES.md");
        ImGui::Text("OpenGL: %s", (const char*)glGetString(GL_VERSION));
        ImGui::Text("Renderer: %s", (const char*)glGetString(GL_RENDERER));
        if (ImGui::Button("Close")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (showChapterSettings) {
        if (ImGui::Begin("Chapter Settings", &showChapterSettings, ImGuiWindowFlags_AlwaysAutoResize)) {
            auto& s = scene.settings;
            bool ch = false;
            ch |= ImGui::InputInt("Chapter Number", &s.chapterNumber);
            ch |= ImGui::InputText("Chapter Title", &s.chapterTitle);
            float start[3] = {s.chapterStartX, s.chapterStartY, s.chapterStartZ};
            if (ImGui::DragFloat3("Start Position", start, 0.1f)) {
                s.chapterStartX = start[0]; s.chapterStartY = start[1]; s.chapterStartZ = start[2]; ch = true;
            }
            ch |= ImGui::InputText("Next Scene", &s.nextScene);
            ch |= ImGui::InputInt("Next Chapter", &s.nextChapter);
            ImGui::TextDisabled("Use an Entity I/O trigger output named EndChapter or LoadScene to advance.");
            if (ch) MarkEdited();
        }
        ImGui::End();
    }
    if (showPhysicsSettings) {
        if (ImGui::Begin("Physics Settings", &showPhysicsSettings, ImGuiWindowFlags_AlwaysAutoResize)) {
            auto& s = scene.settings;
            bool ch = false;
            ch |= ImGui::DragFloat3("Gravity", &s.gravity.x, 0.05f);
            ch |= ImGui::Checkbox("Floor", &s.floorEnabled);
            ch |= ImGui::DragFloat("Floor Y", &s.floorY, 0.05f);
            ch |= ImGui::SliderFloat("Floor Restitution", &s.floorRestitution, 0, 1);
            ch |= ImGui::SliderFloat("Floor Friction", &s.floorFriction, 0, 2);
            float hz = 1.0f / s.fixedTimestep;
            if (ImGui::SliderFloat("Fixed Hz", &hz, 20, 240)) { s.fixedTimestep = 1.0f / hz; ch = true; }
            ch |= ImGui::SliderInt("Solver Iterations", &s.solverIterations, 1, 16);
            ImGui::SeparatorText("Environment");
            ch |= ImGui::ColorEdit3("Ambient", &s.ambient.x);
            ch |= ImGui::ColorEdit3("Sky Top", &s.skyTop.x);
            ch |= ImGui::ColorEdit3("Sky Horizon", &s.skyHorizon.x);
            ch |= ImGui::ColorEdit3("Sky Ground", &s.skyGround.x);
            ch |= ImGui::ColorEdit3("Fog Color", &s.fogColor.x);
            ch |= ImGui::DragFloat("Fog Density", &s.fogDensity, 0.0001f, 0.0f, 0.05f, "%.4f");
            ch |= ImGui::DragFloat("Environment", &s.environmentIntensity, 0.01f, 0.0f, 4.0f);
            if (ch) MarkEdited();
        }
        ImGui::End();
    }
    if (showUpdater) {
        if (ImGui::Begin("Editor Updates", &showUpdater, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Current version: %s", CurrentVersion().c_str());
            if (ImGui::Button("Check for Updates")) updateInfo = CheckForUpdates();
            if (updateInfo.checked) {
                if (!updateInfo.ok) {
                    ImGui::TextColored(ImVec4(1, 0.45f, 0.35f, 1), "%s", updateInfo.error.c_str());
                } else {
                    ImGui::Text("Latest release: %s", updateInfo.latest.c_str());
                    ImGui::TextColored(updateInfo.available ? ImVec4(1, 0.72f, 0.25f, 1) : ImVec4(0.5f, 0.9f, 0.6f, 1),
                                       "%s", updateInfo.available ? "An update is available." : "You are up to date.");
                    if (!updateInfo.downloadUrl.empty()) {
                        if (ImGui::Button("Update Now")) {
                            std::string saved, err;
                            updateStatus.clear();
                            if (!DownloadUpdate(updateInfo, &saved, &err)) {
                                updateStatus = err;
                            } else if (!InstallUpdate(saved, "StrataEditor", &err)) {
                                updateStatus = err;
                            } else {
                                updateStatus = "Update installer launched. The editor will restart after it closes.";
                                window.RequestClose();
                            }
                        }
                        ImGui::SameLine();
                    }
                    if (ImGui::Button("Open Releases Page")) OpenUpdateUrl(updateInfo.url);
                    if (!updateInfo.downloadUrl.empty())
                        ImGui::TextDisabled("Package: %s", updateInfo.assetName.c_str());
                    else
                        ImGui::TextDisabled("No update package is attached for this platform.");
                    if (!updateStatus.empty()) ImGui::TextWrapped("%s", updateStatus.c_str());
                    if (!updateInfo.notes.empty()) {
                        ImGui::Separator();
                        ImGui::TextWrapped("%s", updateInfo.notes.c_str());
                    }
                }
            } else {
                ImGui::TextDisabled("The updater checks the public GitHub release endpoint.");
            }
        }
        ImGui::End();
    }
    if (showFgd) {
        if (ImGui::Begin("FGD Entity Classes", &showFgd, ImGuiWindowFlags_AlwaysAutoResize)) {
            if (fgdEntities.empty()) ImGui::TextDisabled("File > Import FGD... to load entity schemas.");
            for (const auto& e : fgdEntities) {
                std::string label = std::string(e.solid ? "[Solid] " : "[Point] ") + e.classname;
                if (ImGui::Button(label.c_str())) CreateFgdEntity(e);
                if (!e.description.empty()) { ImGui::SameLine(); ImGui::TextDisabled("%s", e.description.c_str()); }
            }
        }
        ImGui::End();
    }
    if (showStats) {
        if (ImGui::Begin("Stats", &showStats, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("FPS: %.1f (%.2f ms)", fps, fps > 0 ? 1000.0f / fps : 0.0f);
            ImGui::Text("Objects: %zu", scene.ObjectCount());
            ImGui::Text("Draw calls: %d", renderer.DrawCalls());
            ImGui::Text("Undo steps: %zu  Redo: %zu", undoStack.size(), redoStack.size());
            ImGui::Text("Audio: %s", AudioSystem::Get().Available() ? "OpenAL" : "unavailable");
        }
        ImGui::End();
    }
}

bool EditorApp::HasUnsavedChanges() const {
    return sceneModified || editDirty || AnyScriptDirty();
}

void EditorApp::DrawClosePrompt() {
    if (!closeConfirm) return;
#ifdef __EMSCRIPTEN__
    const char* leave = "Close";    // a browser tab cannot exit; leaving means back to the project menu
#else
    const char* leave = "Exit";
#endif
    const char* title = "Save before leaving?";
    if (!ImGui::IsPopupOpen(title)) ImGui::OpenPopup(title);
    ImGui::SetNextWindowSize(ImVec2(420, 0), ImGuiCond_Always);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextWrapped("There are unsaved changes in the scene or script editor.");
    ImGui::Spacing();
    if (ImGui::Button((std::string("Save and ") + leave).c_str(), ImVec2(140, 0))) {
        bool ok = true;
        if (sceneModified || editDirty) ok = SaveScene();
        if (ok && AnyScriptDirty()) ok = SaveAllScripts();
        if (ok) {
            closeConfirm = false;
            closeConfirmed = true;
            quit = true;
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button((std::string("Discard and ") + leave).c_str(), ImVec2(150, 0))) {
        closeConfirm = false;
        closeConfirmed = true;
        quit = true;
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(90, 0))) {
        closeConfirm = false;
        closeConfirmed = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void EditorApp::Frame() {
    // Start the ImGui frame first so the current cursor position is available to the
    // gameplay gate. The viewport hover flag is from the previous frame; combining it
    // with the current cursor rect makes the click that leaves the Game View safe.
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    if (!pendingLayoutIni.empty()) {   // a saved workspace must load before NewFrame
        ImGui::LoadIniSettingsFromMemory(pendingLayoutIni.c_str(), pendingLayoutIni.size());
        pendingLayoutIni.clear();
    }
    ImGui::NewFrame();

    ImGuiIO& io = ImGui::GetIO();
    fps = fps * 0.9f + io.Framerate * 0.1f;
    float dt = std::min(io.DeltaTime, 0.1f);

    bool inGameRect = false;
    if (play != PlayState::Edit && viewTab == ViewTab::Game && viewportVisible &&
        viewportSize[0] > 0 && viewportSize[1] > 0) {
        Vec2 mp = {io.MousePos.x, io.MousePos.y};
        inGameRect = mp.x >= viewportOrigin[0] && mp.y >= viewportOrigin[1] &&
                     mp.x <= viewportOrigin[0] + viewportSize[0] &&
                     mp.y <= viewportOrigin[1] + viewportSize[1];
    }
    Input::SetGameplayBlocked(!(gameplayInputActive && inGameRect && Input::IsWindowFocused()));
    gameplayInputActive = false;
    if (lookCaptured && (!viewportVisible || play != PlayState::Edit)) SetLookCapture(false);

    if (play == PlayState::Playing) {
        { ProfileScope ps(profiler, PhaseRuntime); runtime.Update(dt); }
        if (runtime.ConsumeQuitRequest()) { if (mockBuild == 2) StopMockBuild(); else Stop(); }
        std::string nextScene;
        if (runtime.ConsumeRequestedScene(nextScene)) {
            Stop();
            if (sceneModified) SaveScene();
            if (OpenScene(nextScene)) Play();
            else STRATA_ERROR("Chapter scene load failed: {}", nextScene);
        }
    }

    if (mockBuild) {
        DrawMockBuild();
    } else {
    HandleShortcuts();
    DrawMenuBar();
    if (!inProject) {
        DrawProjectManager();
    } else {
        DrawToolbar();
        SetupDockspace();
        viewportVisible = false;
        { ProfileScope ps(profiler, PhaseViewport); DrawViewport(); }
        auto panelsStart = std::chrono::steady_clock::now();
        DrawViewportTools();
        DrawHierarchy();
        DrawInspector();
        DrawBrowser();
        DrawAssetBrowser();
        DrawOutput();
        DrawProfiler();
        DrawSceneInspector();
        DrawBuildLog();
        if (play == PlayState::Edit) CommitEdits(ImGui::IsMouseDown(0));
        profiler.Record(PhasePanels, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - panelsStart).count());
    }
    DrawConsole();
    DrawCommandPalette();
    DrawScriptEditor();
    DrawMaterialEditor();
    DrawAnimationEditor();
    DrawUIDesigner();
    DrawNavigation();
    DrawMisc();
    DrawPreferences();
    DrawShortcuts();
    DrawClosePrompt();
    }
    if (showFps) {
        ImGui::SetNextWindowBgAlpha(0.5f);
        ImGui::SetNextWindowPos({ImGui::GetMainViewport()->WorkPos.x + 8, ImGui::GetMainViewport()->WorkPos.y + 44});
        ImGui::Begin("##fps", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking);
        ImGui::Text("%.0f FPS", fps);
        ImGui::End();
    }

    DrawNotifications();
    SaveConfig();   // preferences persist as soon as they change (the web build never reaches shutdown)
    {
        ProfileScope ps(profiler, PhaseRender);
        ImGui::Render();
        Framebuffer::BindDefault(window.FramebufferWidth(), window.FramebufferHeight());
        glClearColor(0.08f, 0.08f, 0.09f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }
    profiler.EndFrame();
    Perf().drawCalls = renderer.DrawCalls();
    Timers().EndFrame();
    PollDebugServer();
}

// Reads back the window framebuffer (real pixels) and writes a PNG.
static bool SaveScreenshot(const std::string& file, int w, int h) {
    std::vector<unsigned char> px((size_t)w * h * 3);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    stbi_flip_vertically_on_write(1);
    return stbi_write_png(file.c_str(), w, h, 3, px.data(), w * 3) != 0;
}

int EditorApp::Run(int argc, char** argv) {
    std::string openPath;
    // Static: on the web the main loop outlives this call, so the step lambda must not reference stack locals.
    static int autoQuitFrames; autoQuitFrames = -1;
    bool autoPlay = false;
    bool noShadows = false;
    bool noBloom = false, noFxaa = false;
    bool noViewModel = false;
    bool startGameView = false;
    bool checkUpdates = false;
    int startupSlot = 1;
    int startupView = 0;
    std::string scriptToOpen;
    static std::string shotPath; shotPath.clear();
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--frames" && i + 1 < argc) autoQuitFrames = std::atoi(argv[++i]);
        else if (a == "--play") autoPlay = true;
        else if (a == "--no-shadows") noShadows = true;
        else if (a == "--no-bloom") noBloom = true;
        else if (a == "--no-fxaa") noFxaa = true;
        else if (a == "--no-viewmodel") noViewModel = true;
        else if (a == "--game-view") startGameView = true;
        else if (a == "--check-updates") checkUpdates = true;
        else if (a == "--slot" && i + 1 < argc) startupSlot = std::atoi(argv[++i]);
        else if (a == "--view" && i + 1 < argc) {
            std::string v = argv[++i];
            startupView = v == "top" ? 1 : v == "front" ? 2 : v == "right" ? 3 : 0;
        }
        else if (a == "--tool" && i + 1 < argc) {
            std::string v = argv[++i];
            tool = v == "rotate" ? GizmoTool::Rotate : v == "scale" ? GizmoTool::Scale : GizmoTool::Move;
        }
        else if (a == "--script" && i + 1 < argc) scriptToOpen = argv[++i];
        else if (a == "--screenshot" && i + 1 < argc) shotPath = argv[++i];
        else if (a[0] != '-') openPath = a;
    }

    if (checkUpdates) {
        UpdateInfo info = CheckForUpdates();
        if (!info.ok) { STRATA_ERROR("Update check failed: {}", info.error); return 1; }
        STRATA_INFO("Current {}  Latest {}  {}", info.current, info.latest,
                    info.available ? "update available" : "up to date");
        return 0;
    }

    WindowDesc wd;
    wd.title = "Strata Editor";
    wd.width = 1600; wd.height = 900; wd.maximized = false;
    if (!window.Create(wd)) { STRATA_FATAL("Could not create window / OpenGL 3.3 context"); return 1; }
    Input::Attach(&window);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    LoadUiFont();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
#ifndef __EMSCRIPTEN__
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;   // web: arrow keys steer the camera instead
#endif
    io.IniFilename = nullptr;
    std::string ini = fs::Join(fs::UserDataDirectory(), "editor_layout.ini").string();
    fs::CreateDirectories(fs::UserDataDirectory());
    LoadConfig();
    InstallNotifications();
    static std::string iniStore = ini;
    io.IniFilename = iniStore.c_str();
    ImGui_ImplGlfw_InitForOpenGL(window.Handle(), true);
    #ifdef __EMSCRIPTEN__
    ImGui_ImplOpenGL3_Init("#version 300 es");
#else
    ImGui_ImplOpenGL3_Init("#version 330");
#endif
    ApplyTheme();

    if (!renderer.Initialize()) { STRATA_FATAL("Renderer initialisation failed"); return 1; }
    AssetManager::Get().SetGpuEnabled(true);
    fly.position = {0, 3, 9};
    fly.yawDeg = 0.0f;
    fly.pitchDeg = -10.0f;
    NewScene();
    if (noShadows) rs.shadows = false;
    if (noBloom) rs.bloom = false;
    if (noFxaa) rs.fxaa = false;
    viewModelEnabled = !noViewModel;
    AudioSystem::Get().Initialize();
    Time::Initialize();

    if (!openPath.empty() && !OpenProject(openPath)) STRATA_ERROR("Could not open project '{}'", openPath);
    if (!scriptToOpen.empty()) OpenScriptEditor(AssetManager::Get().Resolve(scriptToOpen));
    if (startupView != 0) {
        viewMode = startupView;
        fly.SetView(startupView);
    }
    if (startGameView) viewTab = ViewTab::Game;
    if (autoPlay && inProject) {
        Play();
        runtime.Weapons().SetActiveSlot(startupSlot);
    }

    static int frame; frame = 0;
    // One iteration of the main loop; returns false when the editor should exit.
    auto step = [&]() -> bool {
#ifdef __EMSCRIPTEN__
        {   // Keep the GLFW window (and so mouse coordinates) matched to the page size.
            double cw = 0, ch = 0;
            emscripten_get_element_css_size("#canvas", &cw, &ch);
            int ww = 0, wh = 0;
            glfwGetWindowSize(window.Handle(), &ww, &wh);
            if (cw > 0 && ch > 0 && ((int)cw != ww || (int)ch != wh))
                glfwSetWindowSize(window.Handle(), (int)cw, (int)ch);
        }
#endif
        window.PollEvents();
        // Closing the native window must go through the same unsaved-work prompt as File > Exit.
#ifdef __EMSCRIPTEN__
        glfwSetWindowShouldClose(window.Handle(), GLFW_FALSE);   // the page cannot close; never end the loop
#endif
        if (window.ShouldClose()) {
            if (HasUnsavedChanges()) {
                glfwSetWindowShouldClose(window.Handle(), GLFW_FALSE);
                closeConfirm = true;
            } else return false;
        }
        Time::Tick();
        Input::BeginFrame();
        Frame();
        Input::EndFrame();
        if (quit && !closeConfirmed) {
            if (HasUnsavedChanges()) {
                quit = false;
                closeConfirm = true;
            }
#ifndef __EMSCRIPTEN__
            else return false;
#endif
        }
#ifdef __EMSCRIPTEN__
        if (quit) {   // File > Exit / Discard / Save: return to the project menu instead of ending the loop
            if (inProject) {
                sceneModified = editDirty = scriptEditorDirty = false;
                scriptUI.tabs.clear(); scriptUI.active = -1;
                CloseProject();
            }
            quit = false;
            closeConfirmed = false;
        }
#else
        if (quit && closeConfirmed) return false;
#endif
        bool last = autoQuitFrames >= 0 && frame + 1 >= autoQuitFrames;
        if (last && !shotPath.empty()) {   // capture before the swap so the back buffer is valid
            bool ok = SaveScreenshot(shotPath, window.FramebufferWidth(), window.FramebufferHeight());
            STRATA_INFO("Screenshot {}: {}", ok ? "written" : "FAILED", shotPath);
        }
        window.SwapBuffers();
        if (autoQuitFrames >= 0 && ++frame >= autoQuitFrames) return false;
        return true;
    };
#ifdef __EMSCRIPTEN__
    // The browser owns the loop; it never returns (shutdown happens when the tab closes).
    static auto stepRef = step;
    emscripten_set_main_loop_arg([](void*) { if (!stepRef()) emscripten_cancel_main_loop(); }, nullptr, 0, 1);
#else
    while (step()) {}
#endif

    if (play != PlayState::Edit) Stop();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    AudioSystem::Get().Shutdown();
    window.Destroy();
    return 0;
}

void EditorApp::LoadConfig() {
    savedConfig = fs::ReadText(fs::Join(fs::UserDataDirectory(), "editor.cfg"));
    EditorPrefs p = ParseEditorPrefs(savedConfig);
    arrowLookSpeed = p.arrowLookSpeed;
    theme = (ThemeKind)p.theme;
    for (int i = 0; i < 3; ++i) accent[i] = p.accent[i];
    hideTooltips = p.hideTooltips;
    showFps = p.showFps;
    snapEnabled = p.snapEnabled;
    snapStep = p.snapStep;
    angleStep = p.angleStep;
    showHierarchy = p.showHierarchy;
    showInspector = p.showInspector;
    showBrowser = p.showBrowser;
    showViewportTools = p.showViewportTools;
    uiScale = p.uiScale;
    activeWorkspace = p.workspace;
}

void EditorApp::SaveConfig() const {
    EditorPrefs p;
    p.arrowLookSpeed = arrowLookSpeed;
    p.theme = (int)theme;
    for (int i = 0; i < 3; ++i) p.accent[i] = accent[i];
    p.hideTooltips = hideTooltips;
    p.showFps = showFps;
    p.snapEnabled = snapEnabled;
    p.snapStep = snapStep;
    p.angleStep = angleStep;
    p.showHierarchy = showHierarchy;
    p.showInspector = showInspector;
    p.showBrowser = showBrowser;
    p.showViewportTools = showViewportTools;
    p.uiScale = uiScale;
    p.workspace = activeWorkspace;
    std::string text = SerializeEditorPrefs(p);
    if (text == savedConfig) return;
    if (fs::WriteText(fs::Join(fs::UserDataDirectory(), "editor.cfg"), text)) savedConfig = text;
}

} // namespace strata
