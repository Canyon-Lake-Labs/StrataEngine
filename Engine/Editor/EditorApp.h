// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Assets/AssetManager.h"
#include "Assets/Project.h"
#include "Core/DebugTools.h"
#include "Core/Updater.h"
#include "Editor/EditorBuildLog.h"
#include "Editor/EditorNotifications.h"
#include "Editor/EditorProfiler.h"
#include "Editor/ScriptEditorState.h"
#include "Map/Fgd.h"
#include "Platform/Window.h"
#include "Renderer/Camera.h"
#include "Renderer/Framebuffer.h"
#include "Renderer/SceneRenderer.h"
#include "Runtime/Runtime.h"
#include "Scene/Scene.h"
#include <memory>
#include <string>
#include <vector>

namespace strata {

enum class PlayState { Edit, Playing, Paused };
enum class GizmoTool { Move, Rotate, Scale };
enum class EditorTool { Select, Block, Entity };
enum class ViewTab { Scene, Game };
enum class ThemeKind { Dark, Light, Industrial };

// One console command as shown in the command palette.
struct CommandInfo {
    const char* name;
    const char* args;   // "" when the command needs no arguments, e.g. "<path>"
    const char* desc;
    bool needsArgs;     // true when running it bare would only print a usage hint
};

struct PaletteState {
    bool open = false;
    bool focus = false;
    std::string query;
    int selected = 0;
    std::string hint;   // shown when a command still needs arguments
};

struct ConsoleState {
    std::string input;
    std::string filter;
    std::vector<std::string> history;
    int historyPos = -1;
    bool open = false;
    bool scrollToEnd = true;
    bool focusInput = false;
    bool showInfo = true, showWarn = true, showError = true;
    std::vector<std::string> suggestions;
};

// Central editor state. Panels are implemented in separate translation units
// (Editor*.cpp) as members of this class.
class EditorApp {
public:
    int Run(int argc, char** argv);

    // --- Core state
    Window window;
    SceneRenderer renderer;
    Framebuffer viewFbo;
    Scene scene;
    Project project;
    Runtime runtime;
    Camera camera;
    FlyCamera fly;
    RenderSettings rs;
    PlayState play = PlayState::Edit;
    ViewTab viewTab = ViewTab::Scene;
    bool viewModelEnabled = true;
    bool showPhysicsDebug = false;
    bool showNavigation = false;
    bool inProject = false;
    bool quit = false;
    bool showFps = false;
    float fps = 0.0f;

    // --- Tools
    GizmoTool tool = GizmoTool::Move;
    EditorTool editorTool = EditorTool::Select;
    int viewMode = 0;              // 0 perspective, 1 top, 2 front, 3 right
    int entityPalette = 0;
    bool localSpace = false;
    bool showViewportTools = true;      // floating tool palette over the Viewport
    bool showViewportHelp = true;       // controls hint text in the Viewport
    float arrowLookSpeed = 1.0f;        // arrow-key camera look speed multiplier (saved in editor.cfg)
    void LoadConfig();
    void SaveConfig() const;            // writes editor.cfg only when a preference changed
    mutable std::string savedConfig;    // last text written to / read from editor.cfg
    bool hideTooltips = false;          // hide editor hover tooltips and viewport hints
    bool resetViewportToolsPos = false;
    bool viewportVisible = false, viewportSceneMode = false;   // set by DrawViewport each frame
    float viewportOrigin[2] = {0, 0};
    float viewportSize[2] = {0, 0};
    bool gameplayInputActive = false;   // set by DrawViewport: Game View is running and hovered
    bool lookCaptured = false;          // RMB look has locked the cursor in the Scene Editor
    void SetLookCapture(bool on);       // EditorViewport.cpp
    bool snapEnabled = false;
    float snapStep = 0.5f, angleStep = 15.0f;
    ThemeKind theme = ThemeKind::Dark;
    float accent[3] = {0.95f, 0.55f, 0.15f};
    float uiScale = 1.0f;               // ImGui FontScaleMain (Preferences)

    // --- Panels
    bool showHierarchy = true, showInspector = true, showBrowser = true, showProjectSettings = false;
    bool showAssets = false;
    bool showAbout = false, showPhysicsSettings = false, showStats = false, showChapterSettings = false;
    bool showUpdater = false;
    UpdateInfo updateInfo;
    std::string updateStatus;
    bool showFgd = false;
    std::vector<FgdEntity> fgdEntities;
    bool showScriptEditor = false;
    bool showMaterialEditor = false;
    bool showAnimationEditor = false;
    bool showUIDesigner = false;
    std::string scriptEditorPath;
    std::string scriptEditorText;
    std::string scriptEditorStatus;
    bool scriptEditorDirty = false;
    ScriptEditorState scriptUI;
    ConsoleState console;
    // Workspaces (EditorWorkspaceUI.cpp): presets rebuild the dock layout, custom ones are ini files.
    std::string activeWorkspace = "General";
    std::string pendingPreset;         // preset to apply when the dockspace is next built
    std::string pendingLayoutIni;      // custom layout text, loaded before NewFrame
    bool resetLayoutNext = false;
    char workspaceNameBuf[64] = "";
    void ApplyWorkspace(const std::string& name);
    bool SaveWorkspace(const std::string& name);
    void DrawWorkspaceMenu();
    NotificationCenter notes;          // Warn/Error log lines surface as toasts (EditorNotify.cpp)
    int notesSink = -1;
    bool showNotifications = false;
    void InstallNotifications();
    void DrawNotifications();          // toasts + history window
    bool showPreferences = false, showShortcuts = false;
    char shortcutFilterBuf[64] = "";
    // Bottom panels (EditorPanels.cpp): all dockable, toggled from Window.
    bool showOutput = false, showProfiler = false, showBuildLog = false;
    bool showSceneInspector = false;
    DebugServer debugServer;
    int debugPort = 9229;
    std::string inspectFilter;
    FrameProfiler profiler;
    BuildLog buildLog;
    bool outputShowInfo = true, outputShowWarn = true, outputShowError = true, outputAutoScroll = true;
    std::string outputFilter;
    void DrawOutput();
    void DrawProfiler();
    void DrawSceneInspector();
    void PollDebugServer();
    void DrawBuildLog();
    void DrawPreferences();            // EditorPreferencesUI.cpp
    void DrawShortcuts();

    // --- Undo/redo (scene snapshots)
    std::string committed;
    std::vector<std::string> undoStack, redoStack;
    bool editDirty = false;
    bool sceneModified = false;
    std::string playSnapshot;
    bool closeConfirm = false;     // window X/Exit with unsaved work
    bool closeConfirmed = false;   // user confirmed Save/Discard
    bool HasUnsavedChanges() const;
    void DrawClosePrompt();

    // --- Scene / project operations (EditorScene.cpp)
    void NewScene();
    bool OpenScene(const std::string& projectRelativeOrAbs);
    GameObject* CreateWeaponFromAsset(const std::string& assetRef);
    bool SaveScene();
    bool SaveSceneAs(const std::string& relPath);
    bool OpenProject(const std::string& projFile);
    bool CreateProject(const std::string& parentDir, const std::string& name, const std::string& templateId);
    void CloseProject();
    void MarkEdited() { editDirty = true; }
    void CommitEdits(bool mouseBusy);
    void ResetHistory();
    void Undo();
    void Redo();
    void ImportVmf();
    void ImportFgd();
    void CreateFgdEntity(const FgdEntity& entity);
    GameObject* CreateObject(const std::string& kind);
    // Prefabs (EditorScene.cpp): plain copies saved under Assets/Prefabs.
    bool CreatePrefabFromSelection();
    GameObject* InstantiatePrefab(const std::string& relPath, GameObject* parent = nullptr);
    GameObject* CreateObjectAt(const std::string& kind, const Vec3& position);
    GameObject* CreateBlock(const Vec3& a, const Vec3& b);
    void CarveSelection();
    Vec3 PlacementPoint() const;
    void FocusSelection();
    void DeleteSelection();
    void RemoveAllWeapons();
    void DuplicateSelection();
    void CopySelection();                 // internal scene clipboard (snapshot)
    void PasteClipboard();                // duplicate; never relocates objects
    std::vector<std::string> clipboard;  // serialized root subtrees
    bool hasClipboard = false;
    void ReselectAfterRestore(UUID primary);
    void SelectFirstRootIfNone();

    // --- Build (EditorBuild.cpp)
    bool ExportStandaloneBuild(bool chooseFolder, std::string* exportedPlayer = nullptr);
    void BuildAndRun();
    bool CompileGameBuild(bool chooseFolder);
    void DrawProjectSettings();
    // Web only: no compiler or player binary exists in the browser, so Build plays a fake
    // compile log and then runs the scene fullscreen as if it were an exported game.
    int mockBuild = 0;             // 0 off, 1 "compiling", 2 running fullscreen
    double mockStart = 0.0;
    void StartMockBuild();
    void StopMockBuild();
    void DrawMockBuild();
    void CreateScriptAsset(bool gdscript);
    std::string lastExportDir;

    // --- Play mode (EditorScene.cpp)
    void Play();
    void Pause();
    void Stop();
    void StepOnce();

    // --- UI (one file each)
    void ApplyTheme();                 // EditorTheme.cpp
    void DrawMenuBar();                // EditorMenus.cpp
    void DrawToolbar();
    void DrawViewportTools();          // EditorMenus.cpp
    void DrawViewport();               // EditorViewport.cpp
    void DrawHierarchy();              // EditorHierarchy.cpp
    void DrawInspector();              // EditorInspector.cpp
    void DrawBrowser();                // EditorBrowser.cpp
    void DrawAssetBrowser();           // EditorAssets.cpp
    void DrawScriptEditor();           // EditorScriptEditor.cpp
    void DrawMaterialEditor();         // EditorMaterialEditor.cpp
    void DrawAnimationEditor();        // EditorAnimation.cpp
    void DrawUIDesigner();         // EditorUI.cpp
    void DrawNavigation();             // EditorNavigation.cpp
    void DrawNavigationOverlay(class SceneRenderer& renderer);
    bool AnyScriptDirty() const;
    bool SaveAllScripts();
    void OpenScriptEditor(const fs::Path& path);
    void DrawConsole();                // EditorConsole.cpp
    void DrawCommandPalette();         // EditorConsole.cpp
    void OpenCommandPalette();
    void RunAction(const std::string& id);   // palette menu actions (EditorConsole.cpp)
    void DrawProjectManager();         // EditorProjectManager.cpp
    void DrawMisc();                   // about / physics settings / stats
    void HandleShortcuts();

    // --- Console commands (EditorConsole.cpp)
    void ExecCommand(const std::string& line);
    std::vector<std::string> CommandNames() const;
    static const std::vector<CommandInfo>& CommandTable();
    PaletteState palette;
    UUID pendingRename = UUID(0);      // Hierarchy starts renaming this object next frame

    // Native file dialog (zenity/kdialog). Returns "" when cancelled or unavailable.
    static std::string NativeDialog(bool save, bool folder, const std::string& title);
    static bool NativeDialogAvailable();

private:
    void Frame();
    void SetupDockspace();
    // Project manager scratch
    char m_pmName[96] = "MyStrataProject";
    char m_pmDir[512] = "";
    char m_pmOpen[512] = "";
    int m_pmTemplate = 1;
    std::string m_pmError;
    std::string m_browserDir;      // project-relative folder shown in the browser
    struct AssetBrowserState;
    std::shared_ptr<AssetBrowserState> m_assets;   // EditorAssets.cpp
    friend struct EditorAccess;
};

// Templates (TemplateBuilder.cpp)
struct TemplateInfo { const char* id; const char* title; const char* description; };
const std::vector<TemplateInfo>& ProjectTemplates();
// Writes template scene + scripts into an already-created project (assets under project.root).
bool PopulateTemplate(const std::string& templateId, const Project& project, std::string* error = nullptr);
void BuildTestChamber(Scene& scene);
bool ExportTemplates(const fs::Path& templatesDir);

} // namespace strata
