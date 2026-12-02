// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Scene/project operations, undo/redo and play mode for the editor.
#include "Editor/EditorApp.h"
#include "Assets/WeaponAsset.h"
#include "Audio/AudioSystem.h"
#include "Core/Log.h"
#include "Core/Time.h"
#include "Map/Csg.h"
#include "Map/Fgd.h"
#include "Map/Vmf.h"
#include "Physics/Physics.h"
#include "Scene/Prefab.h"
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
    ResolveSceneWeapons(scene);   // weapon assets win over cached scene values; missing ones fall back
    sceneModified = false;
    ResetHistory();
    STRATA_INFO("Opened scene '{}' ({} objects)", scene.name, scene.ObjectCount());
    return true;
}

GameObject* EditorApp::CreateWeaponFromAsset(const std::string& assetRef) {
    fs::Path file = AssetManager::Get().Resolve(assetRef);
    WeaponComponent tmp;
    std::string err;
    if (!LoadWeaponAsset(file, tmp, &err)) {
        STRATA_ERROR("Cannot create weapon from '{}': {}", assetRef, err);
        return nullptr;
    }
    CommitEdits(false);
    auto* o = scene.CreateObject(scene.UniqueName(tmp.printName.empty() ? "Weapon" : tmp.printName));
    auto* w = o->Add<WeaponComponent>();
    *w = tmp;
    w->owner = o;
    w->weaponAssetPath = assetRef;
    if (auto* sel = scene.PrimarySelection()) scene.SetParent(o, sel);
    scene.Select(o);
    MarkEdited();
    return o;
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
    fly = FlyCamera();
    fly.position = {0, 3, 9};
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
    if (mockBuild) StopMockBuild();
    if (play != PlayState::Edit) Stop();
    inProject = false;
    viewTab = ViewTab::Scene;
    scene.Clear();
    AssetManager::Get().SetRoot(fs::Path());
    window.SetTitle("Strata Editor");
}

void EditorApp::ImportVmf() {
    if (play != PlayState::Edit) { STRATA_WARN("Stop play mode before importing a VMF"); return; }
    std::string path = NativeDialog(false, false, "Import VMF");
    if (path.empty()) return;
    std::string error;
    if (!ImportVmfFile(path, scene, &error)) {
        STRATA_ERROR("VMF import failed: {}", error);
        return;
    }
    MarkEdited();
    ResetHistory();
    STRATA_INFO("Imported VMF '{}'", path);
}

void EditorApp::ImportFgd() {
    std::string path = NativeDialog(false, false, "Import FGD");
    if (path.empty()) return;
    std::vector<FgdEntity> entities;
    std::string error;
    if (!LoadFgdFile(path, entities, &error)) {
        STRATA_ERROR("FGD import failed: {}", error);
        return;
    }
    fgdEntities = std::move(entities);
    showFgd = true;
    STRATA_INFO("Imported {} FGD entity classes", fgdEntities.size());
}

void EditorApp::CreateFgdEntity(const FgdEntity& entity) {
    if (play != PlayState::Edit) return;
    GameObject* o = scene.CreateObject(scene.UniqueName(entity.classname));
    o->transform.position = PlacementPoint();
    auto* io = o->Add<EntityIOComponent>();
    io->targetName = o->name;
    if (entity.solid) {
        auto* box = o->Add<BoxCollider>();
        box->isTrigger = false;
    }
    scene.Select(o);
    MarkEdited();
}

void EditorApp::CreateScriptAsset(bool gdscript) {
    if (!inProject) { STRATA_WARN("Open a project before creating a script"); return; }
    std::string path = NativeDialog(true, false, gdscript ? "New GDScript" : "New Lua script");
    if (path.empty()) {
        if (NativeDialogAvailable()) return;   // user cancelled the picker
        fs::Path dir = project.AssetsDir() / "Scripts";
        fs::CreateDirectories(dir);
        std::string base = gdscript ? "new_script" : "new_script";
        std::string ext = gdscript ? ".gd" : ".lua";
        path = (dir / (base + ext)).string();
        for (int i = 1; fs::Exists(path); ++i)
            path = (dir / (base + "_" + std::to_string(i) + ext)).string();
    }
    if (fs::Extension(path).empty()) path += gdscript ? ".gd" : ".lua";
    fs::CreateDirectories(fs::Path(path).parent_path());
    const char* gd =
        "extends Node\n\n"
        "@export var speed: float = 45.0\n\n"
        "func _ready():\n"
        "    print(\"Ready: \" + self.get_name())\n\n"
        "func _process(delta):\n"
        "    self.rotate_y(speed * delta)\n\n"
        "func _physics_process(delta):\n"
        "    # Put movement or physics here.\n"
        "    pass\n";
    const char* lua =
        "-- Attach this Script component to an object.\n"
        "local speed = 45.0\n\n"
        "function init(self)\n"
        "  log(\"Ready: \" .. self:getName())\n"
        "end\n\n"
        "function update(self, dt)\n"
        "  local rx, ry, rz = self:getRotation()\n"
        "  self:setRotation(rx, ry + speed * dt, rz)\n"
        "end\n";
    if (!fs::WriteText(path, gdscript ? gd : lua)) {
        STRATA_ERROR("Could not create script '{}'", path);
        return;
    }
    STRATA_INFO("Created {} script '{}'", gdscript ? "GDScript" : "Lua", path);
    OpenScriptEditor(fs::Path(path));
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

Vec3 EditorApp::PlacementPoint() const {
    // Hammer-style "create at the view center" fallback. The Block/Entity tools
    // use an exact surface point instead.
    return fly.position + fly.Forward() * 8.0f;
}

GameObject* EditorApp::CreateObjectAt(const std::string& kind, const Vec3& position) {
    GameObject* o = CreateObject(kind);
    if (o) o->transform.position = position;
    return o;
}

GameObject* EditorApp::CreateBlock(const Vec3& a, const Vec3& b) {
    Vec3 mn(std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z));
    Vec3 mx(std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z));
    Vec3 size = Max(mx - mn, Vec3(0.05f));
    auto* o = scene.CreatePrimitive("cube", scene.UniqueName("Block"));
    o->transform.position = (mn + mx) * 0.5f;
    o->transform.scale = size;
    if (auto* box = o->Get<BoxCollider>()) box->size = {1, 1, 1};
    if (auto* rb = o->Add<Rigidbody>()) rb->isStatic = true;
    if (auto* mr = o->Get<MeshRenderer>()) {
        mr->material.albedo = {0.52f, 0.54f, 0.58f};
        mr->material.roughness = 0.82f;
    }
    scene.Select(o);
    MarkEdited();
    return o;
}

void EditorApp::CarveSelection() {
    if (play != PlayState::Edit) return;
    auto ids = scene.Selection();
    if (ids.size() < 2) {
        STRATA_WARN("Carve needs a selected cutter and at least one target (select two or more objects)");
        return;
    }
    GameObject* cutter = scene.PrimarySelection();
    if (!cutter) return;
    AABB cb = PhysicsWorld::ColliderBounds(*cutter);
    if (!cb.Valid()) { STRATA_WARN("Cutter '{}' has no collider", cutter->name); return; }

    std::vector<GameObject*> targets;
    for (UUID id : ids) {
        if (auto* o = scene.FindById(id); o && o != cutter) targets.push_back(o);
    }
    int carved = 0;
    for (GameObject* target : targets) {
        AABB tb = PhysicsWorld::ColliderBounds(*target);
        if (!tb.Valid()) continue;
        auto pieces = csg::SubtractBox(tb, cb);
        if (pieces.size() == 1 && pieces[0].min == tb.min && pieces[0].max == tb.max) continue;
        Material sourceMaterial;
        if (auto* mr = target->Get<MeshRenderer>()) sourceMaterial = mr->material;
        std::string name = target->name;
        scene.Destroy(target);
        for (size_t i = 0; i < pieces.size(); ++i) {
            auto* o = scene.CreatePrimitive("cube", scene.UniqueName(name + " Piece " + std::to_string(i + 1)));
            o->transform.position = pieces[i].Center();
            o->transform.scale = pieces[i].Size();
            if (auto* mr = o->Get<MeshRenderer>()) mr->material = sourceMaterial;
            if (auto* rb = o->Add<Rigidbody>()) rb->isStatic = true;
            ++carved;
        }
    }
    scene.ClearSelection();
    MarkEdited();
    STRATA_INFO("Carved {} resulting piece(s)", carved);
}

void EditorApp::FocusSelection() {
    if (auto* o = scene.PrimarySelection()) {
        Vec3 p = o->transform.WorldPosition();
        float d = std::max(2.5f, Length(o->transform.WorldScale()) * 1.8f);
        fly.Focus(p, d);
    }
}

GameObject* EditorApp::CreateObject(const std::string& kind) {
    GameObject* o = nullptr;
    Vec3 base = PlacementPoint();
    if (kind == "empty") o = scene.CreateObject(scene.UniqueName("GameObject"));
    else if (kind == "folder") {
        o = scene.CreateObject(scene.UniqueName("Folder"));
        o->isFolder = true;
        pendingRename = o->id;
    }
    else if (kind == "cube" || kind == "sphere" || kind == "cylinder" || kind == "plane") {
        o = scene.CreatePrimitive(kind);
        o->transform.position = base;
        o->transform.position.y = std::max(0.5f, base.y);
        if (kind == "plane") { o->transform.position.y = 0.0f; o->transform.scale = {5, 1, 5}; }
    } else if (kind == "light_point" || kind == "light_spot" || kind == "light_dir") {
        bool dir = kind == "light_dir", spot = kind == "light_spot";
        o = scene.CreateObject(scene.UniqueName(dir ? "Directional Light" : spot ? "Spot Light" : "Point Light"));
        auto* l = o->Add<LightComponent>();
        l->lightType = dir ? LightType::Directional : spot ? LightType::Spot : LightType::Point;
        l->castShadows = dir;
        o->transform.position = base + Vec3(0, 3, 0);
        if (dir || spot) o->transform.euler = {-60, -30, 0};
    } else if (kind == "camera") {
        o = scene.CreateObject(scene.UniqueName("Camera"));
        o->Add<CameraComponent>()->primary = false;
        o->transform.position = camera.position;
        o->transform.euler = camera.rotation.ToEulerDegrees();
    } else if (kind == "entity_io") {
        o = scene.CreateObject(scene.UniqueName("Entity I/O"));
        auto* io = o->Add<EntityIOComponent>();
        io->targetName = o->name;
        auto* box = o->Add<BoxCollider>();
        box->isTrigger = true;
        o->transform.position = base;
    } else if (kind == "displacement") {
        o = scene.CreateObject(scene.UniqueName("Displacement"));
        auto* d = o->Add<DisplacementComponent>();
        d->sizeX = 16.0f; d->sizeZ = 16.0f; d->heightScale = 2.0f;
        d->material.albedo = {0.42f, 0.47f, 0.36f};
        d->material.roughness = 0.9f;
        o->transform.position = base;
    } else if (kind == "game_menu") {
        o = scene.CreateObject(scene.UniqueName("Game Menu"));
        auto* menu = o->Add<MenuComponent>();
        menu->title = "STRATA ENGINE";
        menu->subtitle = "Canyon Lake Labs";
        o->transform.position = base;
    } else if (kind == "weapon_rifle" || kind == "weapon_physgun" || kind == "weapon_shotgun") {
        bool phys = kind == "weapon_physgun";
        bool shotgun = kind == "weapon_shotgun";
        o = scene.CreateObject(scene.UniqueName(phys ? "Physics Gun" : shotgun ? "Shotgun" : "Rifle"));
        auto* w = o->Add<WeaponComponent>();
        w->kind = phys ? WeaponKind::PhysicsGun : WeaponKind::Hitscan;
        w->printName = phys ? "Physics Gun" : "Rifle";
        w->viewModelPath = phys ? "builtin:viewmodel_physgun" : "builtin:viewmodel_rifle";
        w->automatic = !phys;
        w->cycleTime = phys ? 0.18f : 0.11f;
        w->infiniteAmmo = phys;
        w->usePrebuiltFire = !phys;
        w->grabDistance = 9.0f;
        w->viewModelOffset = phys ? Vec3(0.22f, -0.22f, 0.60f) : Vec3(0.20f, -0.20f, 0.55f);
        w->viewModelScale = phys ? Vec3(0.18f) : Vec3(0.16f);
        if (shotgun) {
            w->printName = "Shotgun";
            w->slot = 3;
            w->viewModelPath = "builtin:viewmodel_shotgun";
            w->automatic = false;
            w->cycleTime = 0.85f;
            w->damage = 8.0f;
            w->range = 40.0f;
            w->spreadDeg = 3.0f;
            w->pellets = 8;
            w->impulse = 3.0f;
            w->clipSize = w->defaultClip = 6;
            w->reserveAmmo = 24;
            w->reloadTime = 2.2f;
            w->recoil = 3.5f;
            w->viewModelOffset = {0.20f, -0.22f, 0.62f};
            w->viewModelScale = Vec3(0.14f);
            w->muzzleOffset = {0.0f, 0.02f, -0.9f};
        }
        {   // Prefer the project's weapon asset over the built-in stats above.
            std::string ref = std::string("Assets/Weapons/") + (phys ? "physgun" : shotgun ? "shotgun" : "rifle") + ".strweapon";
            if (fs::Exists(AssetManager::Get().Resolve(ref))) {
                w->weaponAssetPath = ref;
                ResolveWeaponAsset(*w);
            }
        }
        o->transform.position = base;
        auto* mr = o->Add<MeshRenderer>();
        mr->meshPath = "builtin:cube";
        mr->material.albedo = phys ? Vec3(0.18f, 0.5f, 0.7f) : Vec3(0.22f, 0.24f, 0.27f);
        mr->material.metallic = 0.7f;
        mr->material.roughness = 0.35f;
        o->transform.scale = {0.28f, 0.16f, 0.8f};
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

void EditorApp::RemoveAllWeapons() {
    if (play != PlayState::Edit) return;
    std::vector<UUID> found;   // ids, not pointers: destroying a parent also destroys its children
    for (auto& o : scene.Objects())
        if (o->Get<WeaponComponent>()) found.push_back(o->id);
    int removed = 0;
    for (UUID id : found)
        if (auto* o = scene.FindById(id)) { scene.Destroy(o); ++removed; }
    scene.ClearSelection();
    if (removed) MarkEdited();
    STRATA_INFO("Removed {} weapon object(s) from the scene", removed);
}

void EditorApp::CopySelection() {
    if (play != PlayState::Edit) return;
    clipboard.clear();
    std::vector<GameObject*> roots;
    for (UUID id : scene.Selection()) {
        GameObject* o = scene.FindById(id);
        if (!o) continue;
        bool nested = false;
        for (GameObject* p = o->transform.parent; p; p = p->transform.parent)
            if (scene.IsSelected(p)) { nested = true; break; }
        if (!nested) roots.push_back(o);
    }
    for (GameObject* o : roots) clipboard.push_back(scene.SubtreeToJson(o).dump());
    hasClipboard = !clipboard.empty();
    if (hasClipboard) STRATA_INFO("Copied {} object subtree(s); Ctrl+V duplicates them", clipboard.size());
    else STRATA_WARN("Nothing selected to copy");
}

void EditorApp::PasteClipboard() {
    if (play != PlayState::Edit) { STRATA_WARN("Stop play mode before pasting"); return; }
    if (!hasClipboard || clipboard.empty()) { STRATA_WARN("Clipboard is empty"); return; }
    scene.ClearSelection();
    int pasted = 0;
    GameObject* first = nullptr;
    for (const std::string& blob : clipboard) {
        Json arr = Json::parse(blob, nullptr, false);
        if (arr.is_discarded()) continue;
        GameObject* o = scene.InstantiateObjects(arr, nullptr);
        if (!o) continue;
        // Paste is a duplicate, never a relocation. Keep the exact copied transform.
        o->name = scene.UniqueName(o->name);
        scene.Select(o, true);
        if (!first) first = o;
        ++pasted;
    }
    if (pasted) {
        MarkEdited();
        STRATA_INFO("Pasted {} duplicate object(s) at their original transforms", pasted);
    } else STRATA_WARN("Clipboard did not contain a valid scene object");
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

// --- Prefabs -----------------------------------------------------------------
bool EditorApp::CreatePrefabFromSelection() {
    if (play != PlayState::Edit) { STRATA_WARN("Stop play mode first"); return false; }
    if (!inProject) { STRATA_WARN("Open a project to save prefabs"); return false; }
    GameObject* sel = scene.PrimarySelection();
    if (!sel) { STRATA_WARN("Select an object to make a prefab from"); return false; }
    fs::Path dir = project.AssetsDir() / "Prefabs";
    std::string base = SanitizePrefabName(sel->name);
    fs::Path file = dir / (base + ".strprefab");
    for (int i = 2; fs::Exists(file); ++i) file = dir / (base + "_" + std::to_string(i) + ".strprefab");
    std::string err;
    if (!SavePrefab(scene, sel, file.string(), &err)) { STRATA_ERROR("Prefab save failed: {}", err); return false; }
    STRATA_INFO("Saved prefab {}", AssetManager::Get().MakeRelative(file));
    return true;
}

GameObject* EditorApp::InstantiatePrefab(const std::string& relPath, GameObject* parent) {
    if (play != PlayState::Edit) { STRATA_WARN("Stop play mode first"); return nullptr; }
    fs::Path file = fs::Path(relPath).is_absolute() ? fs::Path(relPath) : project.root / relPath;
    std::string err;
    GameObject* o = InstantiatePrefabFile(scene, file.string(), parent, &err);
    if (!o) { STRATA_ERROR("Cannot instantiate prefab '{}': {}", relPath, err); return nullptr; }
    o->name = scene.UniqueName(o->name);
    scene.Select(o);
    MarkEdited();
    STRATA_INFO("Instantiated '{}'", o->name);
    return o;
}

// --- Play mode ---------------------------------------------------------------
void EditorApp::Play() {
    if (play == PlayState::Paused) { Pause(); return; }
    if (play != PlayState::Edit) return;
    SetLookCapture(false);
    gameplayInputActive = false;
    CommitEdits(false);
    playSnapshot = scene.Snapshot();
    runtime.Weapons().SetEnabled(project.weaponsEnabled);
    runtime.Start(scene);
    runtime.SetPaused(false);
    play = PlayState::Playing;
    viewTab = ViewTab::Game;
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
    gameplayInputActive = false;
    SetLookCapture(false);
    runtime.Stop();
    AudioSystem::Get().StopAll(scene);
    scene.Restore(playSnapshot);
    ReselectAfterRestore(id);
    playSnapshot.clear();
    play = PlayState::Edit;
    viewTab = ViewTab::Scene;
    committed = scene.Snapshot();
    editDirty = false;
    STRATA_INFO("Play mode stopped; scene restored");
}

} // namespace strata
