// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Standalone player: loads a .strataproj or .strscene and runs it without editor UI.
#include "Assets/AssetManager.h"
#include "Assets/Project.h"
#include "Audio/AudioSystem.h"
#include "Core/Log.h"
#include "Core/Pak.h"
#include "Core/Time.h"
#include "Core/UiFont.h"
#include "Platform/Input.h"
#include "Platform/Window.h"
#include "Renderer/Camera.h"
#include "Renderer/Framebuffer.h"
#include "Renderer/SceneRenderer.h"
#include "Runtime/ControllerDebug.h"
#include "Runtime/MenuUI.h"
#include "Runtime/PlayerShell.h"
#include "Runtime/GameConsole.h"
#include "Runtime/PlayerSettings.h"
#include "Runtime/SaveGame.h"
#include "Runtime/Runtime.h"
#include "Scene/Scene.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <ctime>
#include <vector>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "third_party/stb/stb_image_write.h"

using namespace strata;

static bool SavePlayerScreenshot(const std::string& file, int w, int h) {
    std::vector<unsigned char> px((size_t)w * h * 3);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    stbi_flip_vertically_on_write(1);
    return stbi_write_png(file.c_str(), w, h, 3, px.data(), w * 3) != 0;
}

// A compiled game ships as <name>.pak next to the executable (see CompileGame). When no path is
// given, mount it and start from the project file stored inside.
static std::string MountBundledPak() {
    for (auto& e : fs::ListDirectory(fs::ExecutableDirectory())) {
        if (e.isDirectory || fs::Extension(e.path) != "pak") continue;
        std::string perr;
        auto pak = Pak::Open(e.path, &perr);
        if (!pak) { STRATA_ERROR("Cannot open {}: {}", e.path.string(), perr); continue; }
        for (auto& n : pak->Names())
            if (n.find('/') == std::string::npos && fs::Extension(n) == "strataproj") {
                fs::MountPak(fs::ExecutableDirectory(), pak);
                return (fs::ExecutableDirectory() / n).string();
            }
    }
    return {};
}

#if defined(STRATA_GAME_LIBRARY)
#if defined(_WIN32)
extern "C" __declspec(dllexport) int strata_game_main(int argc, char** argv) {
#else
extern "C" __attribute__((visibility("default"))) int strata_game_main(int argc, char** argv) {
#endif
#else
int main(int argc, char** argv) {
#endif
    Log::Initialize();
    std::string path, shotPath;
    int maxFrames = -1;
    bool noSplash = false, noMenu = false, noIntro = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--frames") && i + 1 < argc) maxFrames = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--screenshot") && i + 1 < argc) shotPath = argv[++i];
        else if (!std::strcmp(argv[i], "--no-splash")) noSplash = true;
        else if (!std::strcmp(argv[i], "--no-menu")) noMenu = true;
        else if (!std::strcmp(argv[i], "--no-intro")) noIntro = true;
        else if (argv[i][0] != '-') path = argv[i];
    }
    if (path.empty()) path = MountBundledPak();
    if (path.empty()) {
        STRATA_ERROR("usage: StrataPlayer <project.strataproj | scene.strscene> [--frames N] [--no-splash] [--no-menu] [--no-intro]");
        return 2;
    }

    Scene scene;
    Project project;
    std::string err, scenePath;
    bool hasProject = false;
    fs::Path projectRoot;
    if (fs::Extension(path) == "strataproj") {
        if (!Project::Load(path, project, &err)) { STRATA_ERROR("Cannot load project: {}", err); return 1; }
        hasProject = true;
        projectRoot = project.root;
        AssetManager::Get().SetProject(project);
        scenePath = (project.root / project.startScene).string();
    } else {
        scenePath = path;
        // Scenes inside <project>/Assets/... resolve assets against the project root.
        fs::Path dir = fs::Absolute(fs::Path(path)).parent_path();
        while (!dir.empty() && dir != dir.parent_path() && dir.filename() != "Assets") dir = dir.parent_path();
        if (dir.filename() == "Assets") projectRoot = dir.parent_path();
        else projectRoot = fs::Absolute(fs::Path(path)).parent_path();
        AssetManager::Get().SetRoot(projectRoot);
    }

    // Presentation: only projects carry splash/menu config. A bare .strscene launches straight into the game.
    PresentationConfig pres = hasProject ? project.presentation : PresentationConfig();
    // The project splash is gone; only the engine intro animation plays before the menu.
    const bool useSplash = false;
    const bool useMenu = hasProject && pres.menu.startWithMenu && !noMenu;
    pres.menu.startWithMenu = useMenu;   // the pause overlay shows "Main Menu" only when a menu exists
    std::string menuScenePath = scenePath;
    if (useMenu && !pres.menu.backgroundScene.empty()) menuScenePath = AssetManager::Get().Resolve(pres.menu.backgroundScene).string();
    if (!scene.Load(useMenu ? menuScenePath : scenePath, &err)) {
        STRATA_ERROR("Cannot load scene '{}': {}", useMenu ? menuScenePath : scenePath, err);
        return 1;
    }

    WindowDesc wd;
    wd.title = hasProject ? project.name : "Strata Player - " + scene.name;
    Window window;
    if (!window.Create(wd)) { STRATA_FATAL("Could not create window / OpenGL 3.3 context"); return 1; }
    Input::Attach(&window);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    LoadUiFont();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplGlfw_InitForOpenGL(window.Handle(), true);
    ImGui_ImplOpenGL3_Init("#version 330");
    SceneRenderer renderer;
    if (!renderer.Initialize()) { STRATA_FATAL("Renderer initialisation failed"); return 1; }
    AssetManager::Get().SetGpuEnabled(true);
    AudioSystem::Get().Initialize();
    Time::Initialize();

    Framebuffer fbo;
    fbo.Create(window.FramebufferWidth(), window.FramebufferHeight());
    Runtime runtime;
    runtime.Weapons().SetEnabled(hasProject ? project.weaponsEnabled : true);
    GameConsole console;
    RenderSettings rs;
    rs.grid = false;
    rs.outline = false;
    rs.overlays = false;

    const std::string settingsKey = hasProject ? project.name : fs::Stem(fs::Path(path));
    PlayerShell shell;
    shell.Init(&window, pres, SavesDirectory(projectRoot), settingsKey, LoadPlayerSettings(PlayerSettingsPath(settingsKey)),
               PlayerSettingsPath(settingsKey));
    shell.ApplySettingsToSystems();

    Camera fallback;   // used when the scene has no camera object
    fallback.position = {0, 5, 12};
    fallback.rotation = Quat::FromEuler({-18, 0, 0});

    bool inGame = false;
    std::string currentScene = scenePath;   // absolute path of the scene being played
    auto relScene = [&](const std::string& abs) {
        fs::Path r = fs::Path(abs).lexically_relative(projectRoot);
        return (r.empty() || r.generic_string().rfind("..", 0) == 0) ? abs : r.generic_string();
    };
    auto startGame = [&](const std::string& sceneAbs, const SaveData* save) {
        if (inGame) runtime.Stop();
        inGame = false;
        std::string loadError;
        if (!scene.Load(sceneAbs, &loadError)) {
            shell.ShowToast("Cannot load scene: " + loadError, true);
            return false;
        }
        if (save && !ApplySave(scene, *save, &loadError)) {
            shell.ShowToast("Cannot restore save: " + loadError, true);
            return false;
        }
        currentScene = sceneAbs;
        if (save) runtime.Scripts().SetVars(save->vars);   // chapter changes keep vars; loading a save restores them
        runtime.Start(scene);
        // The standalone shell owns startup/menu presentation; do not let a scene's
        // legacy MenuComponent auto-open its own menu over the new player menu.
        runtime.SetMenuOpen(false);
        if (save) ApplySavedPlayerPose(scene, *save);   // Runtime::Start repositions the Player at chapter start
        inGame = true;
        shell.OnGameStarted();
        return true;
    };
    auto showMenu = [&]() {
        if (inGame) { runtime.Stop(); AudioSystem::Get().StopAll(scene); inGame = false; }
        runtime.Scripts().SetVars(Json::object());
        std::string loadError;
        if (!scene.Load(menuScenePath, &loadError)) shell.ShowToast("Cannot load menu scene: " + loadError, true);
        shell.BeginMenu();
    };
    auto writeSave = [&](const std::string& baseName) {
        SaveData sd = CaptureSave(scene, baseName, hasProject ? project.name : settingsKey, relScene(currentScene));
        sd.vars = runtime.Scripts().Vars();
        fs::Path dir = SavesDirectory(projectRoot);
        fs::Path file = SavePathFor(dir, UniqueSaveStem(dir, baseName));
        std::string saveError;
        if (WriteSave(file, sd, &saveError)) shell.ShowToast("Game saved: " + sd.name, false);
        else shell.ShowToast("Save failed: " + saveError, true);
        shell.RefreshSaves();
    };
    auto saveName = [&](const char* prefix) {
        return std::string(prefix) + " " + FormatSaveTimestamp((int64_t)std::time(nullptr));
    };

    // Engine intro (Strata Source) always precedes the project's own splash/menu; --no-intro or a
    // screenshot/headless frame budget skips it.
    const bool useIntro = !noIntro && !noSplash && maxFrames < 0 && shotPath.empty();
    auto afterIntro = [&]() {
        if (useSplash) shell.BeginSplash();
        else if (useMenu) shell.BeginMenu();
        else startGame(scenePath, nullptr);
    };
    if (useIntro) shell.BeginEngineIntro();
    else if (useSplash) shell.BeginSplash();
    else if (useMenu) shell.BeginMenu();
    else startGame(scenePath, nullptr);

    int frame = 0;
    while (!window.ShouldClose()) {
        window.PollEvents();
        Time::Tick();
        Input::BeginFrame();
        const float dt = std::min(Time::UnscaledDeltaTime(), 0.1f);
        if (inGame && !shell.Active() && Input::IsKeyPressed(Key::GraveAccent)) console.Toggle();
        Input::SetGameplayBlocked(shell.Active() || console.Open());
        if (inGame && !shell.Active() && !runtime.MenuOpen() && Input::IsKeyPressed(Key::Escape)) shell.BeginPause();
        if (inGame && !shell.Active() && Input::IsKeyPressed(Key::F5)) writeSave(saveName("Quick Save"));

        if (inGame && !shell.Active()) {
            runtime.Update(dt);
            if (runtime.ConsumeQuitRequest()) window.RequestClose();
            std::string nextScene;
            if (runtime.ConsumeRequestedScene(nextScene)) {
                std::string abs = AssetManager::Get().Resolve(nextScene).string();
                if (!startGame(abs, nullptr)) {   // toast already shown; keep the previous scene running
                    if (scene.Load(currentScene)) { runtime.Start(scene); inGame = true; }
                }
            }
        }

        int w = window.FramebufferWidth(), h = window.FramebufferHeight();
        if (w > 0 && h > 0) {
            fbo.Resize(w, h);
            if (shell.CurrentPage() == PlayerShell::Page::Splash || shell.CurrentPage() == PlayerShell::Page::EngineIntro) {
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glClearColor(0, 0, 0, 1);
                glClear(GL_COLOR_BUFFER_BIT);
            } else {
                Camera cam = fallback;
                GameObject* co = nullptr;
                if (!inGame && !pres.menu.backgroundCamera.empty()) co = scene.Find(pres.menu.backgroundCamera);
                if (!co) co = scene.FindPrimaryCamera();
                if (co) {
                    if (auto* cc = co->Get<CameraComponent>()) {
                        cam.position = co->transform.WorldPosition();
                        cam.rotation = co->transform.WorldRotation();
                        cam.fovDeg = cc->fovDeg; cam.nearZ = cc->nearZ; cam.farZ = cc->farZ;
                        cam.orthographic = cc->orthographic; cam.orthoSize = cc->orthoSize;
                    }
                }
                if (!inGame) {   // slow cinematic sway behind the menu
                    float t = (float)glfwGetTime();
                    cam.position = cam.position + Vec3(std::sin(t * 0.11f) * 0.6f, std::sin(t * 0.07f) * 0.15f, 0.0f);
                    cam.rotation = cam.rotation * Quat::FromEuler({0.0f, std::sin(t * 0.09f) * 2.0f, 0.0f});
                }
                cam.aspect = (float)w / (float)h;
                shell.Settings().ApplyTo(rs);
                Mesh* vmMesh = nullptr;
                Mat4 vmModel;
                Material vmMaterial;
                float vmFov = 54.0f;
                if (inGame && runtime.Weapons().BuildViewModel(scene, cam, vmMesh, vmModel, vmMaterial, vmFov))
                    renderer.SetViewModel(vmMesh, vmModel, vmMaterial, vmFov);
                else
                    renderer.ClearViewModel();
                if (inGame) {
                    for (const auto& beam : runtime.Weapons().Beams())
                        renderer.AddLine(beam.a, beam.b, beam.color);
                    ControllerDebug::QueueLines(scene, renderer, runtime.ControllerDebugAll());
                }
                renderer.Render(scene, cam, fbo, rs);
                // Present: blit the scene framebuffer to the window.
                glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo.Handle());
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
                glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ShellEvents ev = shell.Draw(dt, window.Width(), window.Height());
        if (ev.quit) window.RequestClose();
        if (ev.introFinished) afterIntro();
        if (ev.splashFinished) {
            if (useMenu) shell.BeginMenu();
            else startGame(scenePath, nullptr);
        }
        if (ev.newGame) startGame(hasProject ? (project.root / project.startScene).string() : scenePath, nullptr);
        if (ev.continueGame) {
            auto saves = ListSaves(SavesDirectory(projectRoot));
            if (const SaveInfo* si = NewestValidSave(saves)) ev.loadSavePath = si->path.string();
            else { shell.ShowToast("No valid save to continue", true); shell.BeginMenu(); }
        }
        if (!ev.loadSavePath.empty()) {
            SaveData sd;
            std::string saveError;
            if (!ReadSave(ev.loadSavePath, sd, &saveError)) { shell.ShowToast("Cannot load save: " + saveError, true); shell.BeginMenu(); }
            else {
                std::string target = sd.scenePath.empty() ? scenePath
                    : (fs::Path(sd.scenePath).is_absolute() ? sd.scenePath : (projectRoot / sd.scenePath).string());
                if (!startGame(target, &sd)) shell.BeginMenu();
            }
        }
        if (!ev.chapterScene.empty())
            if (!startGame(AssetManager::Get().Resolve(ev.chapterScene).string(), nullptr)) shell.BeginMenu();
        if (ev.saveGame) writeSave(saveName("Save"));
        if (ev.returnToMenu) showMenu();
        if (inGame && !shell.Active() && !runtime.MenuOpen())
            DrawScriptHud(runtime, 0, 0, ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);
        if (inGame && !shell.Active() && runtime.MenuOpen()) {
            MenuAction action;
            DrawGameMenu(runtime, scene, action);
            if (action.quit) window.RequestClose();
            if (action.restart) { runtime.Stop(); runtime.Start(scene); }
            if (!action.scene.empty()) startGame(AssetManager::Get().Resolve(action.scene).string(), nullptr);
            if (!action.script.empty()) {
                std::string runError;
                if (!runtime.RunScriptFile(action.script, &runError))
                    STRATA_ERROR("Menu script '{}': {}", action.script, runError);
            }
        }
        if (inGame && !shell.Active()) {
            // Background list, so the console and menus draw over the readout.
            ControllerDebug::DrawReadout(scene, ImGui::GetBackgroundDrawList(), 8.0f, console.ShowFps() ? 40.0f : 8.0f,
                                         Time::UnscaledDeltaTime(), runtime.ControllerDebugAll());
            console.Draw(runtime, scene);
            if (console.ConsumeRestart()) { runtime.Stop(); runtime.Start(scene); }
        }
        ImGui::Render();
        Framebuffer::BindDefault(window.FramebufferWidth(), window.FramebufferHeight());
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (!shotPath.empty() && maxFrames >= 0 && frame + 1 >= maxFrames) {
            bool ok = SavePlayerScreenshot(shotPath, window.FramebufferWidth(), window.FramebufferHeight());
            STRATA_INFO("Screenshot {}: {}", ok ? "written" : "FAILED", shotPath);
        }

        Input::EndFrame();
        window.SwapBuffers();
        if (maxFrames >= 0 && ++frame >= maxFrames) break;
    }
    if (inGame) runtime.Stop();
    AudioSystem::Get().StopAll(scene);
    AudioSystem::Get().Shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    window.Destroy();
    Log::Shutdown();
    return 0;
}
