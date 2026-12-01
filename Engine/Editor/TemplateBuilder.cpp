// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Project templates. Scripts are original Lua and GDScript-style examples.
#include "Editor/EditorApp.h"
#include "Assets/WeaponAsset.h"
#include "Core/Log.h"

namespace strata {

namespace {

const char* kSpinnerLua = R"(-- spinner.lua : rotates the object around Y at `speed` degrees per second.
local speed = 45

function init(self)
  log("spinner ready on " .. self:getName())
end

function update(self, dt)
  local rx, ry, rz = self:getRotation()
  self:setRotation(rx, ry + speed * dt, rz)
end
)";

const char* kGDScriptDemo = R"(extends Node

@export var speed: float = 45.0

func _ready():
    print("GDScript ready: " + self.get_name())

func _process(delta):
    self.rotate_y(speed * delta)

func _physics_process(delta):
    # Add movement or force code here.
    pass
)";

const char* kBobLua = R"(-- bob.lua : moves the object up and down with a sine wave (kinematic motion).
local t = 0
local baseY
local amplitude = 0.5
local rate = 2.0

function init(self)
  local _, y = self:getPosition()
  baseY = y
end

function update(self, dt)
  t = t + dt
  local x, _, z = self:getPosition()
  self:setPosition(x, baseY + math.sin(t * rate) * amplitude, z)
end
)";

const char* kPlayerLua = R"(-- player_push.lua : WASD / arrow keys push a dynamic rigidbody, Space jumps.
local force = 6.0
local camera

function init(self)
  camera = Scene.find("Main Camera")
  log("Use WASD to push " .. self:getName() .. ", Space to jump")
end

function update(self, dt)
  -- Match the camera/view yaw and keep the body upright. The camera is a child of
  -- the player, so forward() is the authoritative world view direction.
  local yawDeg = select(2, self:getRotation())
  local fx, fy, fz = 0, 0, 0
  if camera then fx, fy, fz = camera:forward() end
  if math.abs(fx) + math.abs(fz) > 1e-5 then
    yawDeg = math.deg(math.atan2(-fx, -fz))
  end
  self:setRotation(0, yawDeg, 0)
  local dx, dz = 0, 0
  if Input.keyDown("w") or Input.keyDown("up") then dz = dz - 1 end
  if Input.keyDown("s") or Input.keyDown("down") then dz = dz + 1 end
  if Input.keyDown("a") or Input.keyDown("left") then dx = dx - 1 end
  if Input.keyDown("d") or Input.keyDown("right") then dx = dx + 1 end
  if dx ~= 0 or dz ~= 0 then
    self:addVelocity(dx * force * dt, 0, dz * force * dt)
  end
  if Input.keyPressed("space") then
    local vx, vy, vz = self:getVelocity()
    if math.abs(vy) < 0.1 then self:setVelocity(vx, 5, vz) end
  end
end

function onCollision(self, other)
  log(self:getName() .. " touched " .. other:getName())
end
)";

const char* kSpawnerLua = R"(-- spawner.lua : drops a new physics cube every two seconds (max 12).
local timer = 0
local count = 0

function update(self, dt)
  timer = timer + dt
  if timer >= 2.0 and count < 12 then
    timer = 0
    count = count + 1
    local x, y, z = self:getWorldPosition()
    local cube = Scene.create("cube", "Spawned " .. count)
    if cube then cube:setPosition(x, y, z) end
  end
end
)";

GameObject* AddBody(GameObject* o, float mass, bool isStatic = false) {
    auto* rb = o->Add<Rigidbody>();
    rb->mass = mass;
    rb->isStatic = isStatic;
    return o;
}

void SetColor(GameObject* o, float r, float g, float b) {
    if (auto* mr = o->Get<MeshRenderer>()) mr->material.albedo = {r, g, b};
}

void AddScript(GameObject* o, const char* path) { o->Add<ScriptComponent>()->scriptPath = path; }

GameObject* Wall(Scene& s, const char* name, Vec3 pos, Vec3 scale) {
    auto* w = s.CreatePrimitive("cube", name);
    w->transform.position = pos;
    w->transform.scale = scale;
    AddBody(w, 0, true);
    SetColor(w, 0.62f, 0.64f, 0.68f);
    return w;
}

} // namespace


const char* kFpsLua = R"(-- fps_controller.lua : first-person movement with a void respawn.
local speed = 5.0
local spawnX, spawnY, spawnZ = 0, 1.05, 4
local camera

function init(self)
  camera = Scene.find("Main Camera")
end

function update(self, dt)
  local x, y, z = self:getPosition()
  if y < -12 then
    self:setPosition(spawnX, spawnY, spawnZ)
    self:setVelocity(0, 0, 0)
    return
  end
  -- Match the camera/view yaw and keep the body upright. The camera is a child of
  -- the player, so forward() is the authoritative world view direction.
  local yawDeg = select(2, self:getRotation())
  local fx, fy, fz = 0, 0, 0
  if camera then fx, fy, fz = camera:forward() end
  if math.abs(fx) + math.abs(fz) > 1e-5 then
    yawDeg = math.deg(math.atan2(-fx, -fz))
  end
  self:setRotation(0, yawDeg, 0)
  local fwdIn, rightIn = 0, 0
  if Input.keyDown("w") then fwdIn = fwdIn + 1 end
  if Input.keyDown("s") then fwdIn = fwdIn - 1 end
  if Input.keyDown("d") then rightIn = rightIn + 1 end
  if Input.keyDown("a") then rightIn = rightIn - 1 end
  if Input.keyDown("left") then self:setRotation(0, (select(2, self:getRotation())) + 90 * dt, 0) end
  if Input.keyDown("right") then self:setRotation(0, (select(2, self:getRotation())) - 90 * dt, 0) end
  if fwdIn ~= 0 or rightIn ~= 0 then
    -- View-relative: camera forward is -Z at yaw 0 and yaw turns about +Y, so
    -- forward = (-sin, -cos) and right = (cos, -sin).
    local yaw = math.rad(yawDeg)
    local sx = rightIn * math.cos(yaw) - fwdIn * math.sin(yaw)
    local sz = -rightIn * math.sin(yaw) - fwdIn * math.cos(yaw)
    local len = math.sqrt(sx * sx + sz * sz)
    if len > 1 then sx, sz = sx / len, sz / len end
    self:setPosition(x + sx * speed * dt, y, z + sz * speed * dt)
  end
end
)";

const char* kFpsCameraLua = R"(-- fps_camera.lua : attach the camera to the player and look with the mouse.
local player

function init(self)
  player = Scene.find("Player")
end

function update(self, dt)
  if not player then return end
  local dx, dy = Input.mouseDelta()
  local rx = self:getRotation()
  local pitch = rx - dy * 0.12
  if pitch < -80 then pitch = -80 end
  if pitch > 80 then pitch = 80 end
  self:setRotation(pitch, 0, 0)
  -- The body yaws only (never roll/pitch); the camera owns local pitch. Only
  -- touch the body when the mouse actually moved, so arrow-key turning is not
  -- overwritten every frame.
  if dx ~= 0 then
    local _, py = player:getRotation()
    player:setRotation(0, py - dx * 0.12, 0)
  end
end
)";

const char* kThirdLua = R"(-- third_person_camera.lua : follows the Player from behind.
local target
local distance = 7.0
local height = 3.0

function init(self)
  target = Scene.find("Player")
end

function update(self, dt)
  if not target then return end
  local x, y, z = target:getWorldPosition()
  self:setPosition(x, y + height, z + distance)
  self:setRotation(-16, 0, 0)
end
)";

GameObject* MakeCamera(Scene& s, const char* name, Vec3 position, Vec3 euler = {}) {
    auto* c = s.CreateObject(name);
    c->Add<CameraComponent>();
    c->transform.position = position;
    c->transform.euler = euler;
    return c;
}

// Weapon definitions live in project assets (Assets/Weapons/*.strweapon). The
// checked-in sources are Templates/Weapons/; the builder only records which asset
// a weapon uses and caches the loaded values in the scene as the fallback.
struct WeaponSpec { const char* file; const char* printName; int slot; WeaponKind kind; const char* viewModel; bool infinite; };
const WeaponSpec kRifleSpec{"rifle.strweapon", "Rifle", 1, WeaponKind::Hitscan, "builtin:viewmodel_rifle", false};
const WeaponSpec kPhysgunSpec{"physgun.strweapon", "Physics Gun", 2, WeaponKind::PhysicsGun, "builtin:viewmodel_physgun", true};
const WeaponSpec kShotgunSpec{"shotgun.strweapon", "Shotgun", 3, WeaponKind::Hitscan, "builtin:viewmodel_shotgun", false};

fs::Path FindWeaponTemplateDir(const fs::Path& hint = {}) {
    std::vector<fs::Path> candidates;
    if (!hint.empty()) candidates.push_back(hint / "Weapons");
    fs::Path exe = fs::ExecutableDirectory();
    for (fs::Path base : {exe, exe.parent_path(), exe.parent_path().parent_path(), fs::Path(".")})
        candidates.push_back(base / "Templates" / "Weapons");
    for (auto& c : candidates)
        if (fs::Exists(c / "rifle.strweapon")) return c;
    return {};
}

fs::Path g_weaponSourceDir;   // set per PopulateTemplate/ExportTemplates call

// Adds a weapon that references Assets/Weapons/<file>. The identity fields are
// the minimal fallback; the asset (when found) supplies every stat.
WeaponComponent* AddWeapon(GameObject* obj, const WeaponSpec& spec) {
    auto* w = obj->Add<WeaponComponent>();
    w->printName = spec.printName;
    w->slot = spec.slot;
    w->kind = spec.kind;
    w->viewModelPath = spec.viewModel;
    w->infiniteAmmo = spec.infinite;
    w->weaponAssetPath = std::string("Assets/Weapons/") + spec.file;
    if (!g_weaponSourceDir.empty()) {
        std::string err;
        if (!LoadWeaponAsset(g_weaponSourceDir / spec.file, *w, &err))
            STRATA_WARN("template weapon '{}' not cached: {}", spec.file, err);
    }
    return w;
}

bool InstallWeaponAssets(const Project& project, std::string* error) {
    const fs::Path dst = project.AssetsDir() / "Weapons";
    fs::CreateDirectories(dst);
    for (const WeaponSpec* spec : {&kRifleSpec, &kPhysgunSpec, &kShotgunSpec}) {
        const fs::Path out = dst / spec->file;
        bool ok = false;
        if (!g_weaponSourceDir.empty() && fs::Exists(g_weaponSourceDir / spec->file))
            ok = fs::Copy(g_weaponSourceDir / spec->file, out);
        if (!ok) {   // sources not found: identity-only definition, defaults for stats
            STRATA_WARN("Templates/Weapons/{} not found; writing a minimal definition", spec->file);
            WeaponComponent w;
            w.printName = spec->printName; w.slot = spec->slot; w.kind = spec->kind;
            w.viewModelPath = spec->viewModel; w.infiniteAmmo = spec->infinite;
            ok = SaveWeaponAsset(out, w);
        }
        if (!ok) {
            if (error) *error = std::string("cannot write ") + spec->file;
            return false;
        }
    }
    return true;
}

void BuildBasic3D(Scene& s) {
    s.Clear();
    s.name = "Basic 3D";
    s.settings.ambient = {0.25f, 0.27f, 0.32f};
    auto* sun = s.CreateObject("Sun");
    auto* l = sun->Add<LightComponent>();
    l->lightType = LightType::Directional;
    l->castShadows = true;
    sun->transform.euler = {-50, -30, 0};
    MakeCamera(s, "Main Camera", {0, 3, 9}, {-10, 0, 0});
    auto* floor = s.CreatePrimitive("plane", "Floor");
    floor->transform.scale = {20, 1, 20};
    AddBody(floor, 0, true);
    SetColor(floor, 0.42f, 0.45f, 0.5f);
    auto* cube = s.CreatePrimitive("cube", "Cube");
    cube->transform.position = {-2, 0.5f, 0};
    AddBody(cube, 1);
    SetColor(cube, 0.8f, 0.4f, 0.12f);
    auto* sphere = s.CreatePrimitive("sphere", "Sphere");
    sphere->transform.position = {2, 0.6f, 0};
    AddBody(sphere, 0.8f);
    SetColor(sphere, 0.15f, 0.7f, 0.8f);
    s.ClearSelection();
}

void BuildStartPlatform(Scene& s) {
    auto* platform = s.CreatePrimitive("cube", "Start Platform");
    platform->transform.position = {0, -0.5f, 0};
    platform->transform.scale = {10, 1, 10};
    AddBody(platform, 0, true);
    SetColor(platform, 0.30f, 0.33f, 0.38f);
}

void BuildFirstPerson(Scene& s) {
    s.Clear();
    s.name = "First Person";
    s.settings.floorEnabled = false;   // the world is void outside the visible platform
    s.settings.ambient = {0.22f, 0.24f, 0.30f};
    auto* sun = s.CreateObject("Sun");
    auto* light = sun->Add<LightComponent>();
    light->lightType = LightType::Directional;
    light->castShadows = true;
    sun->transform.euler = {-50, -30, 0};
    BuildStartPlatform(s);

    auto* player = s.CreatePrimitive("cylinder", "Player");
    player->transform.position = {0, 1.05f, 4};
    player->transform.scale = {0.7f, 1.8f, 0.7f};
    AddBody(player, 1);
    if (auto* prb = player->Get<Rigidbody>()) prb->lockRotation = true;   // yaw is script-driven only
    SetColor(player, 0.15f, 0.75f, 0.55f);
    AddScript(player, "Assets/Scripts/fps_controller.lua");

    auto* cube = s.CreatePrimitive("cube", "Cube");
    cube->transform.position = {-3, 0.5f, 1};
    if (auto* primitive = cube->Get<BoxCollider>()) cube->Remove(primitive);
    auto* meshCollider = cube->Add<MeshCollider>();
    meshCollider->meshPath = "builtin:cube";
    AddBody(cube, 1);
    SetColor(cube, 0.8f, 0.4f, 0.12f);
    auto* sphere = s.CreatePrimitive("sphere", "Sphere");
    sphere->transform.position = {3, 0.6f, 1};
    AddBody(sphere, 0.8f);
    SetColor(sphere, 0.15f, 0.7f, 0.8f);

    auto* cam = MakeCamera(s, "Main Camera", {0, 1.5f, 0});
    s.SetParent(cam, player);
    cam->transform.position = {0, 0.36f, -0.55f};
    cam->Get<CameraComponent>()->primary = true;
    AddScript(cam, "Assets/Scripts/fps_camera.lua");
    AddWeapon(cam, kRifleSpec);
    AddWeapon(cam, kPhysgunSpec);
    AddWeapon(cam, kShotgunSpec);
    auto* menuObj = s.CreateObject("Game Menu");
    auto* menu = menuObj->Add<MenuComponent>();
    menu->title = "STRATA ENGINE";
    menu->subtitle = "Canyon Lake Labs";
    s.ClearSelection();
}

void BuildThirdPerson(Scene& s) {
    s.Clear();
    s.name = "Third Person";
    s.settings.floorEnabled = false;
    auto* sun = s.CreateObject("Sun");
    auto* light = sun->Add<LightComponent>();
    light->lightType = LightType::Directional;
    light->castShadows = true;
    sun->transform.euler = {-50, -30, 0};
    BuildStartPlatform(s);
    auto* player = s.CreatePrimitive("sphere", "Player");
    player->transform.position = {0, 0.7f, 0};
    AddBody(player, 1);
    SetColor(player, 0.2f, 0.65f, 0.9f);
    auto* cam = MakeCamera(s, "Main Camera", {0, 3.7f, 7}, {-16, 0, 0});
    AddScript(cam, "Assets/Scripts/third_person_camera.lua");
    s.ClearSelection();
}

void BuildGDScriptStarter(Scene& s) {
    BuildBasic3D(s);
    s.name = "GDScript Starter";
    auto* cube = s.CreatePrimitive("cube", "Spinning Cube");
    cube->transform.position = {0, 1.2f, 0};
    cube->transform.scale = {1.2f, 1.2f, 1.2f};
    SetColor(cube, 0.85f, 0.35f, 0.18f);
    AddScript(cube, "Assets/Scripts/spin.gd");
    s.ClearSelection();
}

const std::vector<TemplateInfo>& ProjectTemplates() {
    static const std::vector<TemplateInfo> t = {
        {"empty", "Empty Project", "A sun, a camera and a floor. Nothing else."},
        {"basic", "Basic 3D", "A floor, two physics primitives, a sun and a camera."},
        {"first_person", "First-Person Prototype", "A playable first-person capsule with movement and a camera."},
        {"third_person", "Third-Person Prototype", "A physics player with a following third-person camera."},
        {"test_chamber", "Strata Test Chamber",
         "A walled room with primitives, lights, a camera, physics objects and Lua scripts."},
        {"gdscript", "GDScript Starter",
         "A spinning cube using a Godot-style GDScript attached to the object."},
    };
    return t;
}

void BuildTestChamber(Scene& s) {
    s.Clear();
    s.name = "Test Chamber";
    s.settings.ambient = {0.22f, 0.24f, 0.28f};

    auto* sun = s.CreateObject("Sun");
    auto* sl = sun->Add<LightComponent>();
    sl->lightType = LightType::Directional;
    sl->intensity = 1.0f;
    sl->castShadows = true;
    sun->transform.position = {0, 8, 0};
    sun->transform.euler = {-55, -35, 0};

    auto* cam = s.CreateObject("Main Camera");
    cam->Add<CameraComponent>();
    cam->transform.position = {0, 4.5f, 11};
    cam->transform.euler = {-14, 0, 0};
    AddWeapon(cam, kRifleSpec);
    AddWeapon(cam, kPhysgunSpec);
    AddWeapon(cam, kShotgunSpec);

    // Room: floor + three walls (open front so the camera sees in).
    auto* floor = s.CreatePrimitive("plane", "Floor");
    floor->transform.scale = {16, 1, 16};
    SetColor(floor, 0.45f, 0.47f, 0.5f);
    floor->Get<MeshRenderer>()->material.uvScale = 8.0f;
    AddBody(floor, 0, true);
    Wall(s, "Wall Back", {0, 3, -8}, {16, 6, 0.4f});
    Wall(s, "Wall Left", {-8, 3, 0}, {0.4f, 6, 16});
    Wall(s, "Wall Right", {8, 3, 0}, {0.4f, 6, 16});

    // Lights
    auto* warm = s.CreateObject("Warm Point Light");
    auto* wl = warm->Add<LightComponent>();
    wl->lightType = LightType::Point; wl->color = {1.0f, 0.7f, 0.4f}; wl->intensity = 2.0f; wl->range = 12;
    warm->transform.position = {-4.5f, 3.5f, -2};
    auto* spot = s.CreateObject("Spot Light");
    auto* spl = spot->Add<LightComponent>();
    spl->lightType = LightType::Spot; spl->color = {0.6f, 0.8f, 1.0f}; spl->intensity = 3.0f;
    spl->range = 16; spl->spotAngleDeg = 35; spl->castShadows = true;
    spot->transform.position = {4, 6, 3};
    spot->transform.euler = {-65, 25, 0};

    // Static display primitives
    auto* pedestal = s.CreatePrimitive("cylinder", "Pedestal");
    pedestal->transform.position = {0, 0.5f, -3};
    pedestal->transform.scale = {2, 1, 2};
    AddBody(pedestal, 0, true);
    SetColor(pedestal, 0.3f, 0.32f, 0.38f);

    auto* gem = s.CreatePrimitive("cube", "Spinning Cube");
    gem->transform.position = {0, 2.0f, -3};
    gem->transform.scale = {0.9f, 0.9f, 0.9f};
    gem->transform.euler = {35, 0, 35};
    SetColor(gem, 0.9f, 0.45f, 0.1f);
    gem->Get<MeshRenderer>()->material.emissive = {0.25f, 0.1f, 0.0f};
    AddScript(gem, "Assets/Scripts/spinner.lua");

    auto* orb = s.CreatePrimitive("sphere", "Floating Orb");
    orb->transform.position = {-4.5f, 2.0f, -4};
    SetColor(orb, 0.2f, 0.7f, 0.9f);
    AddScript(orb, "Assets/Scripts/bob.lua");

    // Dynamic physics objects
    auto* ball = s.CreatePrimitive("sphere", "Player Ball");
    ball->transform.position = {0, 1.0f, 3};
    ball->Get<SphereCollider>()->radius = 0.5f;
    AddBody(ball, 1.0f);
    ball->Get<Rigidbody>()->restitution = 0.35f;
    SetColor(ball, 0.85f, 0.2f, 0.25f);
    AddScript(ball, "Assets/Scripts/player_push.lua");

    for (int i = 0; i < 5; ++i) {
        auto* b = s.CreatePrimitive("cube", "Crate " + std::to_string(i + 1));
        b->transform.position = {3.5f + (i % 2) * 0.1f, 0.5f + i * 1.05f, -2};
        AddBody(b, 1.0f);
        SetColor(b, 0.7f, 0.55f, 0.35f);
    }
    for (int i = 0; i < 3; ++i) {
        auto* b = s.CreatePrimitive("sphere", "Bouncer " + std::to_string(i + 1));
        b->transform.position = {-2.0f + i * 1.4f, 5.0f + i * 1.5f, 1};
        AddBody(b, 0.5f);
        b->Get<Rigidbody>()->restitution = 0.7f;
        SetColor(b, 0.3f + 0.3f * i, 0.8f - 0.25f * i, 0.4f);
    }

    auto* spawner = s.CreateObject("Spawner");
    spawner->transform.position = {-3, 8, 3};
    AddScript(spawner, "Assets/Scripts/spawner.lua");

    s.ClearSelection();
}

bool PopulateTemplate(const std::string& id, const Project& project, std::string* error) {
    Scene scene;
    if (id == "first_person" || id == "test_chamber") {
        if (g_weaponSourceDir.empty()) g_weaponSourceDir = FindWeaponTemplateDir();
        if (!InstallWeaponAssets(project, error)) return false;
    }
    if (id == "basic") {
        BuildBasic3D(scene);
    } else if (id == "first_person") {
        BuildFirstPerson(scene);
    } else if (id == "third_person") {
        BuildThirdPerson(scene);
    } else if (id == "gdscript") {
        BuildGDScriptStarter(scene);
        if (!fs::WriteText(project.AssetsDir() / "Scripts" / "spin.gd", kGDScriptDemo)) {
            if (error) *error = "cannot write spin.gd";
            return false;
        }
    } else if (id == "test_chamber") {
        BuildTestChamber(scene);
        const fs::Path dir = project.AssetsDir() / "Scripts";
        struct S { const char* name; const char* text; } files[] = {
            {"spinner.lua", kSpinnerLua}, {"bob.lua", kBobLua},
            {"player_push.lua", kPlayerLua}, {"spawner.lua", kSpawnerLua}};
        for (auto& f : files)
            if (!fs::WriteText(dir / f.name, f.text)) {
                if (error) *error = std::string("cannot write ") + f.name;
                return false;
            }
    } else if (id == "empty") {
        auto* sun = scene.CreateObject("Directional Light");
        auto* lc = sun->Add<LightComponent>();
        lc->lightType = LightType::Directional;
        sun->transform.euler = {-50, -30, 0};
        scene.CreateObject("Main Camera")->Add<CameraComponent>();
        scene.Find("Main Camera")->transform.position = {0, 2, 7};
        auto* fl = scene.CreatePrimitive("plane", "Floor");
        fl->transform.scale = {20, 1, 20};
        fl->Add<Rigidbody>()->isStatic = true;
        scene.name = "Main";
    } else {
        if (error) *error = "unknown template '" + id + "'";
        return false;
    }
    if (id == "first_person") {
        if (!fs::WriteText(project.AssetsDir() / "Scripts" / "fps_controller.lua", kFpsLua) ||
            !fs::WriteText(project.AssetsDir() / "Scripts" / "fps_camera.lua", kFpsCameraLua)) {
            if (error) *error = "cannot write first-person scripts";
            return false;
        }
    }
    if (id == "third_person") {
        if (!fs::WriteText(project.AssetsDir() / "Scripts" / "third_person_camera.lua", kThirdLua)) {
            if (error) *error = "cannot write third_person_camera.lua";
            return false;
        }
    }
    scene.name = "Main";
    std::string err;
    if (!scene.Save((project.root / project.startScene).string(), &err)) {
        if (error) *error = "cannot save scene: " + err;
        return false;
    }
    return true;
}

bool ExportTemplates(const fs::Path& dir) {
    bool ok = true;
    g_weaponSourceDir = FindWeaponTemplateDir(dir);   // dir/Weapons survives the per-template wipe
    for (auto& t : ProjectTemplates()) {
        Project p;
        std::string err;
        fs::Path out = dir / t.id;
        fs::RemoveRecursive(out);
        if (!Project::Create(dir, t.id, p, &err) || !PopulateTemplate(t.id, p, &err)) {
            STRATA_ERROR("Template '{}' export failed: {}", t.id, err);
            ok = false;
        } else STRATA_INFO("Exported template '{}' to {}", t.id, out.string());
    }
    g_weaponSourceDir.clear();
    return ok;
}

} // namespace strata
