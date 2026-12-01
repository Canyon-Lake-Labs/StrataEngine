// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Standalone player: loads a .strataproj or .strscene and runs it without editor UI.
#include "Assets/AssetManager.h"
#include "Assets/Project.h"
#include "Audio/AudioSystem.h"
#include "Core/Log.h"
#include "Core/Time.h"
#include "Core/UiFont.h"
#include "Platform/Input.h"
#include "Platform/Window.h"
#include "Renderer/Camera.h"
#include "Renderer/Framebuffer.h"
#include "Renderer/SceneRenderer.h"
#include "Runtime/MenuUI.h"
#include "Runtime/Runtime.h"
#include "Scene/Scene.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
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

int main(int argc, char** argv) {
    Log::Initialize();
    std::string path, shotPath;
    int maxFrames = -1;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--frames") && i + 1 < argc) maxFrames = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--screenshot") && i + 1 < argc) shotPath = argv[++i];
        else if (argv[i][0] != '-') path = argv[i];
    }
    if (path.empty()) {
        STRATA_ERROR("usage: StrataPlayer <project.strataproj | scene.strscene> [--frames N]");
        return 2;
    }

    Scene scene;
    Project project;
    std::string err, scenePath;
    if (fs::Extension(path) == "strataproj") {
        if (!Project::Load(path, project, &err)) { STRATA_ERROR("Cannot load project: {}", err); return 1; }
        AssetManager::Get().SetProject(project);
        scenePath = (project.root / project.startScene).string();
    } else {
        scenePath = path;
        // Scenes inside <project>/Assets/... resolve assets against the project root.
        fs::Path dir = fs::Absolute(fs::Path(path)).parent_path();
        while (!dir.empty() && dir != dir.parent_path() && dir.filename() != "Assets") dir = dir.parent_path();
        if (dir.filename() == "Assets") AssetManager::Get().SetRoot(dir.parent_path());
        else AssetManager::Get().SetRoot(fs::Absolute(fs::Path(path)).parent_path());
    }
    if (!scene.Load(scenePath, &err)) { STRATA_ERROR("Cannot load scene '{}': {}", scenePath, err); return 1; }

    WindowDesc wd;
    wd.title = "Strata Player - " + scene.name;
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
    runtime.Start(scene);
    RenderSettings rs;
    rs.grid = false;
    rs.outline = false;
    rs.overlays = false;

    Camera fallback;   // used when the scene has no camera object
    fallback.position = {0, 5, 12};
    fallback.rotation = Quat::FromEuler({-18, 0, 0});

    int frame = 0;
    while (!window.ShouldClose()) {
        window.PollEvents();
        Time::Tick();
        Input::BeginFrame();
        if (Input::IsKeyPressed(Key::Escape) && !runtime.MenuOpen()) window.RequestClose();

        runtime.Update(std::min(Time::UnscaledDeltaTime(), 0.1f));
        std::string nextScene;
        if (runtime.ConsumeRequestedScene(nextScene)) {
            runtime.Stop();
            std::string loadError;
            if (scene.Load(AssetManager::Get().Resolve(nextScene).string(), &loadError))
                runtime.Start(scene);
            else
                STRATA_ERROR("Chapter scene load failed: {}", loadError);
        }

        int w = window.FramebufferWidth(), h = window.FramebufferHeight();
        if (w > 0 && h > 0) {
            fbo.Resize(w, h);
            Camera cam = fallback;
            if (GameObject* co = scene.FindPrimaryCamera()) {
                if (auto* cc = co->Get<CameraComponent>()) {
                    cam.position = co->transform.WorldPosition();
                    cam.rotation = co->transform.WorldRotation();
                    cam.fovDeg = cc->fovDeg; cam.nearZ = cc->nearZ; cam.farZ = cc->farZ;
                    cam.orthographic = cc->orthographic; cam.orthoSize = cc->orthoSize;
                }
            }
            cam.aspect = (float)w / (float)h;
            Mesh* vmMesh = nullptr;
            Mat4 vmModel;
            Material vmMaterial;
            float vmFov = 54.0f;
            if (runtime.Weapons().BuildViewModel(scene, cam, vmMesh, vmModel, vmMaterial, vmFov))
                renderer.SetViewModel(vmMesh, vmModel, vmMaterial, vmFov);
            else
                renderer.ClearViewModel();
            for (const auto& beam : runtime.Weapons().Beams())
                renderer.AddLine(beam.a, beam.b, beam.color);
            renderer.Render(scene, cam, fbo, rs);
            // Present: blit the scene framebuffer to the window.
            glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo.Handle());
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        if (runtime.MenuOpen()) {
            MenuAction action;
            DrawGameMenu(runtime, scene, action);
            if (action.quit) window.RequestClose();
            if (action.restart) { runtime.Stop(); runtime.Start(scene); }
            if (!action.scene.empty()) {
                runtime.Stop();
                std::string loadError;
                if (scene.Load(AssetManager::Get().Resolve(action.scene).string(), &loadError)) runtime.Start(scene);
                else STRATA_ERROR("Menu scene load failed: {}", loadError);
            }
            if (!action.script.empty()) {
                std::string runError;
                if (!runtime.RunScriptFile(action.script, &runError))
                    STRATA_ERROR("Menu script '{}': {}", action.script, runError);
            }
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
    runtime.Stop();
    AudioSystem::Get().StopAll(scene);
    AudioSystem::Get().Shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    window.Destroy();
    Log::Shutdown();
    return 0;
}
