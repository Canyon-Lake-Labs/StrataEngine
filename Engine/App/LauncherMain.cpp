// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Tiny launcher for games compiled as a shared library: loads game.dll / game.so from the
// executable's folder and calls its exported strata_game_main().
#include <cstdio>
#include <string>

#if defined(_WIN32)
#include <windows.h>
static std::string SelfDir() {
    char buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameA(nullptr, buf, (DWORD)sizeof(buf));
    std::string s(buf, n);
    size_t i = s.find_last_of("\\/");
    return i == std::string::npos ? "." : s.substr(0, i);
}
static void Fail(const std::string& msg) {
    std::fprintf(stderr, "%s\n", msg.c_str());
    MessageBoxA(nullptr, msg.c_str(), "Strata Game", MB_OK | MB_ICONERROR);
}
int main(int argc, char** argv) {
    std::string dir = SelfDir();
    SetDllDirectoryA(dir.c_str());
    HMODULE lib = LoadLibraryA((dir + "\\game.dll").c_str());
    if (!lib) { Fail("Cannot load game.dll (error " + std::to_string(GetLastError()) + ")"); return 1; }
    auto entry = (int (*)(int, char**))GetProcAddress(lib, "strata_game_main");
    if (!entry) { Fail("game.dll does not export strata_game_main"); return 1; }
    return entry(argc, argv);
}
#else
#include <dlfcn.h>
#include <limits.h>
#include <unistd.h>
int main(int argc, char** argv) {
    char buf[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    std::string dir = ".";
    if (n > 0) {
        std::string s(buf, (size_t)n);
        size_t i = s.find_last_of('/');
        if (i != std::string::npos) dir = s.substr(0, i);
    }
    void* lib = dlopen((dir + "/game.so").c_str(), RTLD_NOW | RTLD_GLOBAL);
    if (!lib) { std::fprintf(stderr, "Cannot load game.so: %s\n", dlerror()); return 1; }
    auto entry = (int (*)(int, char**))dlsym(lib, "strata_game_main");
    if (!entry) { std::fprintf(stderr, "game.so does not export strata_game_main\n"); return 1; }
    return entry(argc, argv);
}
#endif
