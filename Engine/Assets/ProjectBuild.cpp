// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Assets/ProjectBuild.h"
#include "Core/Log.h"
#include <algorithm>
#include <filesystem>
#include <system_error>

namespace strata {

namespace {

BuildResult Fail(const std::string& msg) {
    BuildResult r;
    r.error = msg;
    return r;
}

// True when `inner` is `outer` or lives below it (lexical, after canonicalisation).
bool IsInside(const fs::Path& inner, const fs::Path& outer) {
    auto rel = inner.lexically_relative(outer);
    if (rel.empty()) return false;
    return *rel.begin() != "..";
}

fs::Path Canonical(const fs::Path& p) {
    std::error_code ec;
    fs::Path c = std::filesystem::weakly_canonical(p, ec);
    return ec ? fs::Absolute(p).lexically_normal() : c;
}

bool SafeForLauncher(const std::string& s) {
    return s.find_first_of("\"'`$%&|<>^!\\\r\n") == std::string::npos;
}

} // namespace

fs::Path DefaultExportDir(const Project& project) {
    return project.root / "Build" / project.name;
}

fs::Path FindPlayerExecutable() {
#if defined(_WIN32)
    fs::Path p = fs::ExecutableDirectory() / "StrataPlayer.exe";
#else
    fs::Path p = fs::ExecutableDirectory() / "StrataPlayer";
#endif
    return fs::IsFile(p) ? p : fs::Path();
}

BuildResult ExportStandalone(const Project& project, const fs::Path& destDir, const fs::Path& playerExe) {
    if (!project.Valid()) return Fail("no project is open");
    if (!fs::IsFile(project.file)) return Fail("project file not found: " + project.file.string());
    if (!fs::IsDirectory(project.AssetsDir())) return Fail("project has no Assets folder: " + project.AssetsDir().string());
    if (playerExe.empty() || !fs::IsFile(playerExe))
        return Fail("player executable not found: " + (playerExe.empty() ? std::string("(none)") : playerExe.string()));
    if (destDir.empty()) return Fail("destination directory is empty");

    fs::Path dest = Canonical(destDir);
    fs::Path root = Canonical(project.root);
    if (fs::Exists(dest) && !fs::IsDirectory(dest)) return Fail("destination is a file, not a directory: " + dest.string());
    if (dest == root || IsInside(root, dest))
        return Fail("destination must not be (or contain) the project folder: " + dest.string());
    if (IsInside(dest, Canonical(project.AssetsDir())))
        return Fail("destination must not be inside the project's Assets folder: " + dest.string());

    std::string projName = project.file.filename().string();
    std::string playerName = playerExe.filename().string();
    if (!SafeForLauncher(projName) || !SafeForLauncher(playerName))
        return Fail("project or player file name contains characters unsafe for launcher scripts");

    std::error_code ec;
    std::filesystem::create_directories(dest, ec);
    if (ec) return Fail("cannot create destination '" + dest.string() + "': " + ec.message());

    BuildResult r;
    auto copyFile = [&](const fs::Path& from, const fs::Path& to) {
        std::filesystem::copy_file(from, to, std::filesystem::copy_options::overwrite_existing, ec);
        return !ec;
    };
    if (!copyFile(project.file, dest / projName)) return Fail("cannot copy project file: " + ec.message());

    // Replace any previous Assets copy so deleted assets do not linger in the export.
    fs::Path assetsOut = dest / "Assets";
    std::filesystem::remove_all(assetsOut, ec);
    ec.clear();
    std::filesystem::copy(project.AssetsDir(), assetsOut,
                          std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) return Fail("cannot copy Assets: " + ec.message());

    r.playerPath = dest / playerName;
    if (!copyFile(playerExe, r.playerPath)) return Fail("cannot copy player: " + ec.message());
    fs::SetExecutable(r.playerPath);

    r.launcherUnix = dest / "run.sh";
    std::string sh = "#!/bin/sh\n"
                     "cd \"$(dirname \"$0\")\" || exit 1\n"
                     "exec \"./" + playerName + "\" \"" + projName + "\" \"$@\"\n";
    if (!fs::WriteText(r.launcherUnix, sh)) return Fail("cannot write " + r.launcherUnix.string());
    fs::SetExecutable(r.launcherUnix);

    // A Linux player cannot be launched by a Windows batch file. Keep run.bat
    // explicit instead of silently generating a broken command.
    std::string lowerPlayer = playerName;
    std::transform(lowerPlayer.begin(), lowerPlayer.end(), lowerPlayer.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });
    bool windowsPlayer = lowerPlayer.size() >= 4 && lowerPlayer.substr(lowerPlayer.size() - 4) == ".exe";
    r.launcherWindows = dest / "run.bat";
    std::string bat;
    if (windowsPlayer) {
        bat = "@echo off\r\n"
              "cd /d \"%~dp0\"\r\n"
              "\"" + playerName + "\" \"" + projName + "\" %*\r\n";
    } else {
        bat = "@echo off\r\n"
              "echo This export contains a Linux player; use run.sh, or export with the Windows build.\r\n"
              "exit /b 1\r\n";
    }
    if (!fs::WriteText(r.launcherWindows, bat)) return Fail("cannot write " + r.launcherWindows.string());

#if defined(_WIN32)
    // MinGW builds use these runtime DLLs; copy them next to the player so the
    // exported folder is genuinely standalone.
    const char* runtimeDlls[] = {"libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll"};
    for (const char* dll : runtimeDlls) {
        fs::Path src = playerExe.parent_path() / dll;
        if (fs::IsFile(src) && !copyFile(src, dest / dll))
            return Fail(std::string("cannot copy Windows runtime ") + dll + ": " + ec.message());
    }
#endif

    r.ok = true;
    return r;
}

} // namespace strata
