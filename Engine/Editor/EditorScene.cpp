// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Scene/project operations, undo/redo and play mode for the editor.
#include "Editor/EditorApp.h"
#include "Audio/AudioSystem.h"
#include "Core/Log.h"
#include "Core/Time.h"
#include <algorithm>

namespace strata {

static constexpr size_t kMaxUndo = 100;

void EditorApp::ResetHistory() {
    undoStack.clear();
    redoStack.clear();
    committed = scene.Snapshot();
    editDirty = false;
}

void EditorApp::NewScene() {
    if (play != PlayState::Edit) Stop();
    scene.Clear();
    scene.name = "Untitled";
    scene.filePath.clear();
    auto* sun = scene.CreateObject("Directional Light");
    auto* lc = sun->Add<LightComponent>();
    lc->lightType = LightType::Directional;
    lc->castShadows = true;
    sun->transform.position = {0, 6, 0};
    sun->transform.euler = {-50, -30, 0};
    auto* cam = scene.CreateObject("Main Camera");
    cam->Add<CameraComponent>();
    cam->transform.position = {0, 2, 7};
    auto* floor = scene.CreatePrimitive("plane", "Floor");
    floor->transform.scale = {20, 1, 20};
    sceneModified = false;
    ResetHistory();
    STRATA_INFO("New scene created");
}

bool EditorApp::OpenScene(const std::string& ref) {
    if (play != PlayState::Edit) Stop();
    fs::Path p = AssetManager::Get().Resolve(ref);
    std::string err;
    if (!scene.Load(p.string(), &err)) {
        STRATA_ERROR("Cannot open scene '{}': {}", ref, err);
        return false;
    }
    scene.filePath = p.string();
    sceneModified = false;
    ResetHistory();
    STRATA_INFO("Opened scene '{}' ({} objects)", scene.name, scene.ObjectCount());
    return true;
}

bool EditorApp::SaveScene() {
    if (play != PlayState::Edit) { STRATA_WARN("Stop play mode before saving"); return false; }
    if (scene.filePath.empty()) {
        if (!inProject) { STRATA_WARN("Open a project to save scenes"); return false; }
        std::string n = scene.name.empty() ? "Untitled" : scene.name;
        return SaveSceneAs("Assets/Scenes/" + n + ".strscene");
    }
    std::string err;
    if (!scene.Save(scene.filePath, &err)) { STRATA_ERROR("Save failed: {}", err); return false; }
    sceneModified = false;
    STRATA_INFO("Saved {}", scene.filePath);
    return true;
}

bool EditorApp::SaveSceneAs(const std::string& rel) {
    fs::Path p = AssetManager::Get().Resolve(rel);
    fs::CreateDirectories(p.parent_path());
    std::string err;
    scene.name = fs::Stem(p);
    if (!scene.Save(p.string(), &err)) { STRATA_ERROR("Save failed: {}", err); return false; }
    scene.filePath = p.string();
    sceneModified = false;
    STRATA_INFO("Saved {}", p.string());
    return true;
}

bool EditorApp::OpenProject(const std::string& projFile) {
    Project p;
    std::string err;
    if (!Project::Load(projFile, p, &err)) {
        STRATA_ERROR("Cannot open project: {}", err);
        m_pmError = err;
        return false;
    }
    if (play != PlayState::Edit) Stop();
    project = p;
    inProject = true;
    AssetManager::Get().SetProject(project);
    AddRecentProject(project.file.string());
    m_browserDir = fs::IsDirectory(project.root / "Assets" / "Scenes") ? "Assets/Scenes" : "Assets";
    if (!project.startScene.empty() && fs::Exists(AssetManager::Get().Resolve(project.startScene)))
        OpenScene(project.startScene);
    else
        NewScene();
    SelectFirstRootIfNone();
    orbit = OrbitController();
    window.SetTitle("Strata Editor - " + project.name);
    STRATA_INFO("Opened project '{}'", project.name);
    m_pmError.clear();
    return true;
}

bool EditorApp::CreateProject(const std::string& parentDir, const std::string& name, const std::string& templateId) {
    Project p;
    std::string err;
    if (name.empty() || !Project::Create(parentDir, name, p, &err)) {
        m_pmError = err.empty() ? "invalid project name" : err;
        return false;
    }
    if (!PopulateTemplate(templateId, p, &err)) { m_pmError = err; return false; }
    return OpenProject(p.file.string());
}

void EditorApp::CloseProject() {
    if (play != PlayState::Edit) Stop();
    inProject = false;
    scene.Clear();
    AssetManager::Get().SetRoot(fs::Path());
    window.SetTitle("Strata Editor");
}

void EditorApp::SelectFirstRootIfNone() {
    if (scene.PrimarySelection()) return;
    auto roots = scene.Roots();
    if (!roots.empty()) scene.Select(roots.front());   // selection is editor state, not scene data
}

void EditorApp::ReselectAfterRestore(UUID primary) {
    scene.ClearSelection();
    if (auto* o = scene.FindById(primary)) scene.Select(o);
}

void EditorApp::CommitEdits(bool mouseBusy) {
    if (play != PlayState::Edit) { editDirty = false; return; }
    if (!editDirty || mouseBusy) return;
    std::string now = scene.Snapshot();
    if (now != committed) {
        undoStack.push_back(committed);
        if (undoStack.size() > kMaxUndo) undoStack.erase(undoStack.begin());
        redoStack.clear();
        committed = now;
        sceneModified = true;
    }
    editDirty = false;
}

void EditorApp::Undo() {
    if (play != PlayState::Edit || undoStack.empty()) return;
    GameObject* sel = scene.PrimarySelection();
    UUID id = sel ? sel->id : UUID(0);
    redoStack.push_back(scene.Snapshot());
    scene.Restore(undoStack.back());
    committed = undoStack.back();
    undoStack.pop_back();
    ReselectAfterRestore(id);
    sceneModified = true;
}

void EditorApp::Redo() {
    if (play != PlayState::Edit || redoStack.empty()) return;
    GameObject* sel = scene.PrimarySelection();
    UUID id = sel ? sel->id : UUID(0);
    undoStack.push_back(scene.Snapshot());
    scene.Restore(redoStack.back());
    committed = redoStack.back();
    redoStack.pop_back();
    ReselectAfterRestore(id);
    sceneModified = true;
}

GameObject* EditorApp::CreateObject(const std::string& kind) {
    GameObject* o = nullptr;
    GameObject* parent = nullptr;
    if (kind == "empty") o = scene.CreateObject(scene.UniqueName("GameObject"), parent);
    else if (kind == "cube" || kind == "sphere" || kind == "cylinder" || kind == "plane") {
        o = scene.CreatePrimitive(kind);
        o->transform.position = orbit.target;
        o->transform.position.y = std::max(0.5f, orbit.target.y);
        if (kind == "plane") { o->transform.position.y = 0.0f; o->transform.scale = {5, 1, 5}; }
    } else if (kind == "light_point" || kind == "light_spot" || kind == "light_dir") {
        bool dir = kind == "light_dir", spot = kind == "light_spot";
        o = scene.CreateObject(scene.UniqueName(dir ? "Directional Light" : spot ? "Spot Light" : "Point Light"));
        auto* l = o->Add<LightComponent>();
        l->lightType = dir ? LightType::Directional : spot ? LightType::Spot : LightType::Point;
        l->castShadows = dir;
        o->transform.position = orbit.target + Vec3(0, 3, 0);
        if (dir || spot) o->transform.euler = {-60, -30, 0};
    } else if (kind == "camera") {
        o = scene.CreateObject(scene.UniqueName("Camera"));
        o->Add<CameraComponent>()->primary = false;
        o->transform.position = camera.position;
        o->transform.euler = camera.rotation.ToEulerDegrees();
    } else {
        return nullptr;
    }
    scene.Select(o);
    MarkEdited();
    return o;
}

void EditorApp::DeleteSelection() {
    if (play != PlayState::Edit) return;
    std::vector<UUID> ids = scene.Selection();
    for (auto id : ids)
        if (auto* o = scene.FindById(id)) scene.Destroy(o);
    scene.ClearSelection();
    MarkEdited();
}

void EditorApp::DuplicateSelection() {
    if (play != PlayState::Edit) return;
    std::vector<UUID> ids = scene.Selection();
    scene.ClearSelection();
    for (auto id : ids)
        if (auto* o = scene.FindById(id))
            if (auto* d = scene.Duplicate(o)) scene.Select(d, true);
    MarkEdited();
}

// --- Play mode ---------------------------------------------------------------
void EditorApp::Play() {
    if (play == PlayState::Paused) { Pause(); return; }
    if (play != PlayState::Edit) return;
    CommitEdits(false);
    playSnapshot = scene.Snapshot();
    runtime.Start(scene);
    runtime.SetPaused(false);
    play = PlayState::Playing;
    STRATA_INFO("Play mode started");
}

void EditorApp::Pause() {
    if (play == PlayState::Playing) { play = PlayState::Paused; runtime.SetPaused(true); }
    else if (play == PlayState::Paused) { play = PlayState::Playing; runtime.SetPaused(false); }
}

void EditorApp::StepOnce() {
    if (play == PlayState::Paused) runtime.Update(scene.settings.fixedTimestep, true);
}

void EditorApp::Stop() {
    if (play == PlayState::Edit) return;
    GameObject* sel = scene.PrimarySelection();
    UUID id = sel ? sel->id : UUID(0);
    runtime.Stop();
    AudioSystem::Get().StopAll(scene);
    scene.Restore(playSnapshot);
    ReselectAfterRestore(id);
    playSnapshot.clear();
    play = PlayState::Edit;
    committed = scene.Snapshot();
    editDirty = false;
    STRATA_INFO("Play mode stopped; scene restored");
}

} // namespace strata
