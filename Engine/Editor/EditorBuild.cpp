// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Build menu: standalone export, Compile Game, Project Settings and Build & Run.
#include "Editor/EditorApp.h"
#include "Assets/ProjectBuild.h"
#include "Core/Log.h"
#include <algorithm>
#include <cstdio>
#include <imgui.h>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace strata {

void EditorApp::StartMockBuild() {
    if (!inProject || play != PlayState::Edit) return;
    mockBuild = 1;
    mockStart = ImGui::GetTime();
    SetLookCapture(false);
}

void EditorApp::StopMockBuild() {
    if (mockBuild == 2 && play != PlayState::Edit) Stop();
    mockBuild = 0;
}

// Fullscreen fake "compile" followed by the scene running as a standalone game.
void EditorApp::DrawMockBuild() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGuiIO& io = ImGui::GetIO();
    double t = ImGui::GetTime() - mockStart;
    const char* name = project.name.empty() ? "Game" : project.name.c_str();

    if (mockBuild == 1) {
        static const struct { double at; const char* text; } kLog[] = {
            {0.1, "[strata-build] Target: Web (wasm32)  Config: Release"},
            {0.5, "[strata-build] Validating project manifest"},
            {0.9, "[strata-build] Cooking scenes (1)"},
            {1.4, "[strata-build] Packing assets -> game.pak"},
            {1.9, "[strata-build] Compiling Lua scripts"},
            {2.4, "[strata-build] Linking StrataPlayer"},
            {3.0, "[strata-build] Copying runtime files"},
            {3.4, "[strata-build] Build succeeded"},
        };
        const double total = 3.9;
        ImGui::SetNextWindowPos(vp->Pos);
        ImGui::SetNextWindowSize(vp->Size);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.04f, 0.05f, 1));
        ImGui::Begin("##mockbuild", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking);
        ImGui::PopStyleColor();
        ImGui::SetCursorPos(ImVec2(40, 36));
        ImGui::Text("Building '%s'", name);
        ImGui::Spacing();
        for (auto& l : kLog) {
            if (t < l.at) break;
            ImGui::SetCursorPosX(40);
            ImGui::TextUnformatted(l.text);
        }
        ImGui::SetCursorPos(ImVec2(40, vp->Size.y - 70));
        ImGui::ProgressBar((float)std::min(t / total, 1.0), ImVec2(vp->Size.x - 80, 18));
        ImGui::End();
        if (t >= total) {
            Play();
            viewTab = ViewTab::Game;
            mockBuild = 2;
            mockStart = ImGui::GetTime();
        }
        return;
    }

    DrawViewport();
    // Small exit control, shown for a few seconds and whenever the pointer nears the top edge.
    bool nearTop = io.MousePos.y < 60 || t < 4.0;
    if (nearTop) {
        ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x - 12, vp->Pos.y + 12), ImGuiCond_Always, ImVec2(1, 0));
        ImGui::SetNextWindowBgAlpha(0.55f);
        ImGui::Begin("##mockexit", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking);
        ImGui::Text("%s", name);
        ImGui::SameLine();
        if (ImGui::Button("Quit Game")) StopMockBuild();
        ImGui::End();
    }
    if (play == PlayState::Edit) mockBuild = 0;   // scene requested a stop
}

// Mirrors log output into the Build Log panel while an export/compile/build runs.
struct BuildCapture {
    BuildLog& log;
    int sink = -1;
    bool owner;
    BuildCapture(BuildLog& l, const char* title) : log(l), owner(l.Begin(title)) {
        if (owner) sink = Log::AddSink([&l](const LogEntry& e) { l.Add((int)e.level, e.message); });
    }
    ~BuildCapture() {
        if (!owner) return;
        Log::RemoveSink(sink);
        log.End();
    }
};

bool EditorApp::ExportStandaloneBuild(bool chooseFolder, std::string* exportedPlayer) {
#ifdef __EMSCRIPTEN__
    (void)chooseFolder; (void)exportedPlayer;
    StartMockBuild();
    return false;
#endif
    BuildCapture capture(buildLog, "Export Standalone");
    showBuildLog = true;
    if (!inProject) { STRATA_ERROR("Export failed: no project is open"); return false; }
    if (sceneModified) STRATA_WARN("Scene has unsaved changes; the export contains the last saved scene");

    fs::Path dest = DefaultExportDir(project);
    if (chooseFolder && NativeDialogAvailable()) {
        std::string picked = NativeDialog(false, true, "Export Standalone - choose destination folder");
        if (picked.empty()) { STRATA_INFO("Export cancelled"); return false; }
        dest = picked;
    } else if (chooseFolder) {
        STRATA_INFO("No native folder dialog available; using default folder");
    }

    fs::Path player = FindPlayerExecutable();
    if (player.empty()) {
        STRATA_ERROR("Export failed: StrataPlayer was not found next to the editor ({})", fs::ExecutableDirectory().string());
        return false;
    }
    BuildResult r = ExportStandalone(project, dest, player);
    if (!r.ok) { STRATA_ERROR("Export failed: {}", r.error); return false; }
    lastExportDir = dest.string();
    if (exportedPlayer) *exportedPlayer = r.playerPath.string();
    STRATA_INFO("Exported '{}' to {} (run.sh / run.bat to launch)", project.name, dest.string());
    return true;
}

bool EditorApp::CompileGameBuild(bool chooseFolder) {
#ifdef __EMSCRIPTEN__
    (void)chooseFolder;
    StartMockBuild();
    return false;
#endif
    BuildCapture capture(buildLog, "Compile Game");
    showBuildLog = true;
    if (!inProject) { STRATA_ERROR("Compile failed: no project is open"); return false; }
    if (sceneModified) STRATA_WARN("Scene has unsaved changes; the build contains the last saved scene");

    fs::Path dest = project.build.outputFolder.empty() ? DefaultExportDir(project) : fs::Path(project.build.outputFolder);
    if (chooseFolder && NativeDialogAvailable()) {
        std::string picked = NativeDialog(false, true, "Compile Game - choose output folder");
        if (picked.empty()) { STRATA_INFO("Compile cancelled"); return false; }
        dest = picked;
    }
    CompileInputs in;
    in.player = FindPlayerExecutable();
    in.gameLib = FindGameLibrary();
    in.launcher = FindLauncherExecutable();
    CompileResult r = CompileGame(project, dest, in);
    if (!r.ok) { STRATA_ERROR("Compile failed: {}", r.error); return false; }
    lastExportDir = dest.string();
    STRATA_INFO("Compiled '{}' to {}: {} files packed, {} scripts precompiled", project.name, dest.string(),
                r.filesPacked, r.scriptsCompiled);
    return true;
}

void EditorApp::DrawProjectSettings() {
    if (!showProjectSettings) return;
    ImGui::SetNextWindowSize(ImVec2(460, 0), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Project Settings", &showProjectSettings)) { ImGui::End(); return; }
    if (!inProject) {
        ImGui::TextDisabled("No project is open");
        ImGui::End();
        return;
    }
    BuildSettings& b = project.build;
    bool changed = false;
    ImGui::SeparatorText("Compile Game");
    int backend = b.backend == BuildSettings::Backend::Compiled ? 0 : 1;
    if (ImGui::Combo("Scripting Backend", &backend, "Compiled (Lua bytecode, no source)\0Interpreted (ship scripts as source)\0")) {
        b.backend = backend == 0 ? BuildSettings::Backend::Compiled : BuildSettings::Backend::Interpreted;
        changed = true;
    }
    int output = b.output == BuildSettings::Output::Executable ? 0 : 1;
    if (ImGui::Combo("Output", &output, "Game executable\0Game library (DLL / .so) + launcher\0")) {
        b.output = output == 0 ? BuildSettings::Output::Executable : BuildSettings::Output::Library;
        changed = true;
    }
    char nameBuf[128];
    std::snprintf(nameBuf, sizeof(nameBuf), "%s", b.executableName.c_str());
    if (ImGui::InputTextWithHint("Executable Name", project.name.c_str(), nameBuf, sizeof(nameBuf))) {
        b.executableName = nameBuf;
        changed = true;
    }
    char dirBuf[512];
    std::snprintf(dirBuf, sizeof(dirBuf), "%s", b.outputFolder.c_str());
    if (ImGui::InputTextWithHint("Output Folder", "<project>/Build/<name>", dirBuf, sizeof(dirBuf))) {
        b.outputFolder = dirBuf;
        changed = true;
    }
    if (NativeDialogAvailable()) {
        ImGui::SameLine();
        if (ImGui::Button("Browse...")) {
            std::string picked = NativeDialog(false, true, "Choose output folder");
            if (!picked.empty()) { b.outputFolder = picked; changed = true; }
        }
    }
    ImGui::SeparatorText("Gameplay");
    if (ImGui::Checkbox("Enable weapons", &project.weaponsEnabled)) changed = true;
    ImGui::TextDisabled("Off: no weapon input, view model, beams or crosshair in Play and in compiled games.");
    ImGui::TextDisabled("Output is a packed game: no engine source, scenes/textures/meshes in a .pak.");
    if (changed) {
        std::string err;
        if (!project.Save(&err)) STRATA_ERROR("Cannot save project settings: {}", err);
    }
    ImGui::Separator();
    if (ImGui::Button("Compile Game...") && play == PlayState::Edit) CompileGameBuild(true);
    ImGui::End();
}

void EditorApp::BuildAndRun() {
#ifdef __EMSCRIPTEN__
    StartMockBuild();
    return;
#endif
    BuildCapture capture(buildLog, "Build & Run");
    std::string player;
    if (!ExportStandaloneBuild(false, &player)) { STRATA_ERROR("Build & Run aborted: export did not succeed"); return; }
#if defined(_WIN32)
    STARTUPINFOA si{}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    fs::Path dir = fs::Path(player).parent_path();
    std::string cmd = "\"" + player + "\" \"" + project.file.filename().string() + "\"";
    if (!CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.string().c_str(), &si, &pi)) {
        STRATA_ERROR("Build & Run: could not launch player (error {})", (int)GetLastError());
        return;
    }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
#else
    std::string dir = fs::Path(player).parent_path().string();
    std::string proj = project.file.filename().string();
    pid_t pid = fork();
    if (pid < 0) { STRATA_ERROR("Build & Run: fork failed"); return; }
    if (pid == 0) {
        // Double fork so the player is detached and never becomes a zombie of the editor.
        if (fork() == 0) {
            if (chdir(dir.c_str()) == 0) execl(player.c_str(), player.c_str(), proj.c_str(), (char*)nullptr);
        }
        _exit(0);
    }
    int st = 0;
    waitpid(pid, &st, 0);
#endif
    STRATA_INFO("Launched exported player: {}", player);
}

} // namespace strata
