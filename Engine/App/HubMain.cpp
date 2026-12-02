// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Strata Hub: manage projects and launch the editor, Unity Hub style.
#include "Assets/Project.h"
#include "Core/FileSystem.h"
#include "Core/Json.h"
#include "Core/Log.h"
#include "Core/Updater.h"
#include "Core/UiFont.h"
#include "Editor/EditorApp.h"
#include "Platform/Input.h"
#include "Platform/Window.h"
#include "Renderer/Framebuffer.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#else
#include <unistd.h>
#endif

#ifndef STRATA_VERSION
#define STRATA_VERSION "0.3.0"
#endif

#include "third_party/stb/stb_image_write.h"

using namespace strata;

namespace {

bool SaveHubScreenshot(const std::string& file, int w, int h) {
    std::vector<unsigned char> px((size_t)w * h * 3);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    stbi_flip_vertically_on_write(1);
    return stbi_write_png(file.c_str(), w, h, 3, px.data(), w * 3) != 0;
}

std::string LibraryPath() {
    return (fs::UserDataDirectory() / "hub_projects.json").string();
}

std::vector<std::string> LoadLibrary() {
    std::vector<std::string> out;
    Json j = Json::parse(fs::ReadText(LibraryPath()), nullptr, false);
    if (j.is_discarded() || !j.is_array()) {
        for (const auto& p : LoadRecentProjects()) out.push_back(p);
        return out;
    }
    for (const auto& v : j) if (v.is_string()) out.push_back(v.get<std::string>());
    return out;
}

void SaveLibrary(const std::vector<std::string>& projects) {
    Json j = Json::array();
    for (const auto& p : projects) j.push_back(p);
    fs::CreateDirectories(fs::UserDataDirectory());
    fs::WriteText(LibraryPath(), j.dump(2));
}

void AddToLibrary(std::vector<std::string>& projects, const std::string& path) {
    std::string abs = fs::Absolute(fs::Path(path)).string();
    if (std::find(projects.begin(), projects.end(), abs) == projects.end()) projects.push_back(abs);
    SaveLibrary(projects);
    AddRecentProject(abs);
}

#if defined(_WIN32)
std::wstring Widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), n);
    return out;
}
#endif

fs::Path EngineChoicePath() { return fs::UserDataDirectory() / "hub-engine-choices.json"; }

// project file -> engine version chosen in the Hub. Empty means "the version the project was saved with".
std::string LoadEngineChoice(const std::string& projectPath) {
    Json j = Json::parse(fs::ReadText(EngineChoicePath()), nullptr, false);
    if (j.is_discarded() || !j.is_object() || !j.contains(projectPath) || !j[projectPath].is_string()) return {};
    return j[projectPath].get<std::string>();
}

void SaveEngineChoice(const std::string& projectPath, const std::string& version) {
    Json j = Json::parse(fs::ReadText(EngineChoicePath()), nullptr, false);
    if (j.is_discarded() || !j.is_object()) j = Json::object();
    if (version.empty()) j.erase(projectPath); else j[projectPath] = version;
    fs::CreateDirectories(fs::UserDataDirectory());
    fs::WriteText(EngineChoicePath(), j.dump(2));
}

// Chosen version, else the project's own version, else this build. Falls back when it is not installed.
std::string ResolveEditor(const std::string& projectPath, const Project* p, std::string* usedVersion) {
    std::string want = LoadEngineChoice(projectPath);
    if (want.empty() && p) want = p->engineVersion;
    std::string path = want.empty() ? std::string() : EngineEditorPath(want);
    if (!path.empty()) { if (usedVersion) *usedVersion = want; return path; }
    if (usedVersion) *usedVersion = CurrentVersion();
    return EngineEditorPath(CurrentVersion());
}

void LaunchEditor(const std::string& projectPath, const std::string& editorPath) {
    fs::Path exe = editorPath;
#if defined(_WIN32)
    std::wstring wexe = Widen(exe.string());
    std::wstring wargs = L"\"" + Widen(projectPath) + L"\"";
    ShellExecuteW(nullptr, L"open", wexe.c_str(), wargs.c_str(), nullptr, SW_SHOWNORMAL);
#else
    pid_t pid = fork();
    if (pid == 0) {
        execl(exe.c_str(), exe.c_str(), projectPath.c_str(), (char*)nullptr);
        _exit(127);
    }
#endif
}

void RevealFolder(const std::string& folder) {
#if defined(_WIN32)
    std::wstring wfolder = Widen(folder);
    ShellExecuteW(nullptr, L"open", wfolder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#elif defined(__APPLE__)
    pid_t pid = fork();
    if (pid == 0) { execlp("open", "open", folder.c_str(), (char*)nullptr); _exit(127); }
#else
    pid_t pid = fork();
    if (pid == 0) { execlp("xdg-open", "xdg-open", folder.c_str(), (char*)nullptr); _exit(127); }
#endif
}

std::string FindProjectFile(const fs::Path& folder) {
    if (!fs::IsDirectory(folder)) return {};
    for (const auto& e : fs::ListDirectory(folder)) {
        if (!e.isDirectory && fs::Extension(e.path) == "strataproj") return e.path.string();
    }
    return {};
}

} // namespace

int main(int argc, char** argv) {
    Log::Initialize();
    int maxFrames = -1;
    std::string screenshot;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--frames") && i + 1 < argc) maxFrames = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--screenshot") && i + 1 < argc) screenshot = argv[++i];
    }

    WindowDesc wd;
    wd.title = "Strata Hub";
    wd.width = 1080;
    wd.height = 700;
    Window window;
    if (!window.Create(wd)) { STRATA_FATAL("Could not create Hub window"); return 1; }
    Input::Attach(&window);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    LoadUiFont();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 7.0f;
    style.FrameRounding = 5.0f;
    style.GrabRounding = 5.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.06f, 0.075f, 1);
    style.Colors[ImGuiCol_Header] = ImVec4(0.18f, 0.20f, 0.25f, 1);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.74f, 0.34f, 0.12f, 1);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.74f, 0.34f, 0.12f, 1);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.92f, 0.46f, 0.14f, 1);
    ImGui_ImplGlfw_InitForOpenGL(window.Handle(), true);
    ImGui_ImplOpenGL3_Init("#version 330");

    std::vector<std::string> projects = LoadLibrary();
    char addPath[512] = {};
    char newName[96] = "MyStrataProject";
    char newParent[512] = {};
    std::snprintf(newParent, sizeof newParent, "%s", fs::UserDataDirectory().string().c_str());
    int templateIndex = 1;
    int selected = -1;
    std::string status;
    std::string deletePath;
    bool showDelete = false;
    UpdateInfo updateInfo;
    std::string updateStatus;
    std::vector<EngineRelease> releases;
    bool releasesLoaded = false;
    std::string engineStatus;

    int frame = 0;
    while (!window.ShouldClose()) {
        window.PollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::Begin("##hub", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                    ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);

        ImGui::TextColored(ImVec4(0.95f, 0.55f, 0.18f, 1), "STRATA");
        ImGui::SameLine();
        ImGui::TextDisabled("HUB   %s", STRATA_VERSION);
        ImGui::Separator();

        if (ImGui::BeginTabBar("HubTabs")) {
            if (ImGui::BeginTabItem("Projects")) {
                ImGui::BeginChild("project-list", ImVec2(0, -150), true);
                if (projects.empty()) ImGui::TextDisabled("No projects yet. Add one below or create a new project.");
                int removeIndex = -1;
                for (int i = 0; i < (int)projects.size(); ++i) {
                    Project p;
                    std::string err;
                    bool valid = Project::Load(projects[(size_t)i], p, &err);
                    std::string label = valid ? p.name : fs::FileName(fs::Path(projects[(size_t)i]));
                    if (ImGui::Selectable((label + "##" + std::to_string(i)).c_str(), selected == i, ImGuiSelectableFlags_AllowDoubleClick)) {
                        selected = i;
                        if (ImGui::IsMouseDoubleClicked(0) && valid) LaunchEditor(projects[(size_t)i], ResolveEditor(projects[(size_t)i], &p, nullptr));
                    }
                    ImGui::SameLine();
                    if (valid) ImGui::TextDisabled("  %s", p.root.string().c_str());
                    else ImGui::TextColored(ImVec4(1, 0.4f, 0.35f, 1), "  missing or invalid: %s", projects[(size_t)i].c_str());
                    if (selected == i) {
                        ImGui::Indent();
                        if (ImGui::Button("Open")) {
                            if (valid) LaunchEditor(projects[(size_t)i], ResolveEditor(projects[(size_t)i], &p, nullptr));
                            else status = "Cannot open an invalid project.";
                        }
                        if (valid) {
                            ImGui::SameLine();
                            std::string used;
                            ResolveEditor(projects[(size_t)i], &p, &used);
                            std::string chosen = LoadEngineChoice(projects[(size_t)i]);
                            ImGui::SetNextItemWidth(170);
                            if (ImGui::BeginCombo("##engine", ("Engine " + used + (chosen.empty() ? " (auto)" : "")).c_str())) {
                                if (ImGui::Selectable("Auto (project's version)", chosen.empty()))
                                    SaveEngineChoice(projects[(size_t)i], "");
                                for (const auto& e : ListInstalledEngines())
                                    if (ImGui::Selectable(("Engine " + e.version + (e.current ? " (this Hub)" : "")).c_str(), chosen == e.version))
                                        SaveEngineChoice(projects[(size_t)i], e.version);
                                ImGui::EndCombo();
                            }
                            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Engine used to open this project. Install more in the Engines tab.");
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Remove From Hub")) removeIndex = i;
                        ImGui::SameLine();
                        if (ImGui::Button("Delete Project...")) {
                            deletePath = valid ? p.root.string() : fs::Path(projects[(size_t)i]).parent_path().string();
                            showDelete = true;
                        }
                        if (valid && ImGui::Button("Reveal Folder")) RevealFolder(p.root.string());
                        ImGui::Unindent();
                    }
                    ImGui::Separator();
                }
                if (removeIndex >= 0) { projects.erase(projects.begin() + removeIndex); SaveLibrary(projects); selected = -1; }
                ImGui::EndChild();

                ImGui::Separator();
                ImGui::Text("Add Existing Project");
                ImGui::SetNextItemWidth(-110);
                ImGui::InputText("##addpath", addPath, sizeof addPath);
                ImGui::SameLine();
                if (ImGui::Button("Browse...")) {
                    std::string p = EditorApp::NativeDialog(false, false, "Add Strata project");
                    if (!p.empty()) std::snprintf(addPath, sizeof addPath, "%s", p.c_str());
                }
                ImGui::SameLine();
                if (ImGui::Button("Add")) {
                    std::string p = addPath;
                    if (!p.empty()) {
                        if (fs::IsDirectory(p)) p = FindProjectFile(p);
                        if (!p.empty() && fs::IsFile(p)) { AddToLibrary(projects, p); status = "Project added."; }
                        else status = "Select a .strataproj file or a project folder.";
                    }
                }
                ImGui::Spacing();
                ImGui::Text("Create New Project");
                ImGui::SetNextItemWidth(260);
                ImGui::InputText("Name", newName, sizeof newName);
                ImGui::SetNextItemWidth(-100);
                ImGui::InputText("Parent Folder", newParent, sizeof newParent);
                ImGui::SameLine();
                if (ImGui::Button("Choose...")) {
                    std::string p = EditorApp::NativeDialog(false, true, "Choose project parent folder");
                    if (!p.empty()) std::snprintf(newParent, sizeof newParent, "%s", p.c_str());
                }
                const auto& templates = ProjectTemplates();
                std::vector<const char*> names;
                for (const auto& t : templates) names.push_back(t.title);
                ImGui::SetNextItemWidth(260);
                ImGui::Combo("Template", &templateIndex, names.data(), (int)names.size());
                ImGui::SameLine();
                if (ImGui::Button("Create")) {
                    Project p;
                    std::string err;
                    if (!newName[0] || !Project::Create(newParent, newName, p, &err) || !PopulateTemplate(templates[(size_t)templateIndex].id, p, &err)) {
                        status = "Create failed: " + (err.empty() ? std::string("invalid name or folder") : err);
                    } else {
                        AddToLibrary(projects, p.file.string());
                        status = "Created " + p.name + ".";
                    }
                }
                if (!status.empty()) ImGui::TextWrapped("%s", status.c_str());
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Updates")) {
                ImGui::Text("Strata Editor %s", STRATA_VERSION);
                if (ImGui::Button("Check for Updates")) updateInfo = CheckForUpdates();
                if (updateInfo.checked) {
                    if (!updateInfo.ok) ImGui::TextWrapped("%s", updateInfo.error.c_str());
                    else {
                        ImGui::Text("Latest: %s", updateInfo.latest.c_str());
                        ImGui::TextColored(updateInfo.available ? ImVec4(1, 0.7f, 0.25f, 1) : ImVec4(0.5f, 0.9f, 0.6f, 1),
                                           "%s", updateInfo.available ? "Update available." : "Up to date.");
                        if (!updateInfo.downloadUrl.empty()) {
                            if (ImGui::Button("Update Now")) {
                                std::string saved, err;
                                updateStatus.clear();
                                if (!DownloadUpdate(updateInfo, &saved, &err)) {
                                    updateStatus = err;
                                } else if (!InstallUpdate(saved, "StrataHub", &err)) {
                                    updateStatus = err;
                                } else {
                                    updateStatus = "Update installer launched. The Hub will restart after it closes.";
                                    window.RequestClose();
                                }
                            }
                            ImGui::SameLine();
                        }
                        if (ImGui::Button("Open Releases")) OpenUpdateUrl(updateInfo.url);
                        if (!updateInfo.downloadUrl.empty()) ImGui::TextDisabled("Package: %s", updateInfo.assetName.c_str());
                        else ImGui::TextDisabled("No update package is attached for this platform.");
                        if (!updateStatus.empty()) ImGui::TextWrapped("%s", updateStatus.c_str());
                        if (!updateInfo.notes.empty()) { ImGui::Separator(); ImGui::TextWrapped("%s", updateInfo.notes.c_str()); }
                    }
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Engines")) {
                if (ImGui::Button("Refresh Releases") || !releasesLoaded) {
                    releasesLoaded = true;
                    std::string err;
                    releases = ListEngineReleases(&err);
                    engineStatus = err;
                }
                ImGui::SameLine();
                ImGui::TextDisabled("Install any version side by side, then pick one per project in the Projects tab.");
                if (!engineStatus.empty()) ImGui::TextColored(ImVec4(1, 0.7f, 0.25f, 1), "%s", engineStatus.c_str());
                ImGui::BeginChild("engine-list", ImVec2(0, 0), true);
                auto installed = ListInstalledEngines();
                for (const auto& e : installed) {
                    ImGui::Text("%s", e.version.c_str());
                    ImGui::SameLine();
                    ImGui::TextDisabled(e.current ? "installed (this Hub)" : "installed");
                    if (!e.current) {
                        ImGui::SameLine();
                        if (ImGui::SmallButton(("Uninstall##i" + e.version).c_str())) {
                            std::string err;
                            engineStatus = UninstallEngine(e.version, &err) ? "Removed " + e.version + "." : err;
                        }
                    }
                }
                ImGui::Separator();
                ImGui::TextDisabled("Available");
                for (const auto& r : releases) {
                    bool have = !EngineEditorPath(r.version).empty();
                    ImGui::Text("%s", r.version.c_str());
                    if (VersionNewer(r.version, CurrentVersion())) { ImGui::SameLine(); ImGui::TextColored(ImVec4(1, 0.7f, 0.25f, 1), "newer"); }
                    ImGui::SameLine();
                    if (have) ImGui::TextDisabled("installed");
                    else if (r.downloadUrl.empty()) ImGui::TextDisabled("no package for this platform");
                    else if (ImGui::SmallButton(("Download & Install##r" + r.version).c_str())) {
                        std::string err;
                        engineStatus = InstallEngine(r, &err) ? "Installed " + r.version + "." : "Install failed: " + err;
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton(("Notes##n" + r.version).c_str())) OpenUpdateUrl(r.url);
                }
                if (releases.empty() && releasesLoaded && engineStatus.empty()) ImGui::TextDisabled("No releases found.");
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("About")) {
                ImGui::Text("Strata Hub");
                ImGui::TextDisabled("Canyon Lake Labs");
                ImGui::TextWrapped("Manage Strata projects, create from templates, and launch the editor.");
                ImGui::TextWrapped("This hub is local. Projects are opened in StrataEditor from the same folder.");
                ImGui::Separator();
                bool boldItalic = UiFontBoldItalic();
                ImGui::BeginDisabled(!UiFontHasBoldItalic());
                if (ImGui::Checkbox("Bold Italic UI Font", &boldItalic)) SetUiFontBoldItalic(boldItalic);
                ImGui::EndDisabled();
                if (!UiFontHasBoldItalic()) ImGui::TextDisabled("Arial Bold Italic is not installed on this system.");
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        if (showDelete) ImGui::OpenPopup("Delete Project");
        if (ImGui::BeginPopupModal("Delete Project", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Delete the project folder?");
            ImGui::TextWrapped("%s", deletePath.c_str());
            ImGui::TextColored(ImVec4(1, 0.42f, 0.35f, 1), "This removes the folder and all assets. It cannot be undone.");
            if (ImGui::Button("Delete")) {
                if (fs::RemoveRecursive(deletePath)) {
                    projects.erase(std::remove_if(projects.begin(), projects.end(), [&](const std::string& p) {
                        return fs::Absolute(fs::Path(p)).string().find(deletePath) == 0;
                    }), projects.end());
                    SaveLibrary(projects);
                    status = "Project deleted.";
                } else status = "Delete failed.";
                showDelete = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) { showDelete = false; ImGui::CloseCurrentPopup(); }
            ImGui::EndPopup();
        }

        ImGui::End();
        ImGui::Render();
        Framebuffer::BindDefault(window.FramebufferWidth(), window.FramebufferHeight());
        glClearColor(0.055f, 0.06f, 0.075f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (!screenshot.empty() && maxFrames >= 0 && frame + 1 >= maxFrames)
            SaveHubScreenshot(screenshot, window.FramebufferWidth(), window.FramebufferHeight());
        window.SwapBuffers();
        ++frame;
        if (maxFrames >= 0 && frame >= maxFrames) break;
    }

    SaveLibrary(projects);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    window.Destroy();
    Log::Shutdown();
    return 0;
}
