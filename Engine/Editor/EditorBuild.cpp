// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Build menu: standalone export and Build & Run.
#include "Editor/EditorApp.h"
#include "Assets/ProjectBuild.h"
#include "Core/Log.h"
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

bool EditorApp::ExportStandaloneBuild(bool chooseFolder, std::string* exportedPlayer) {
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

void EditorApp::BuildAndRun() {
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
