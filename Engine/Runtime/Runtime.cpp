// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/DebugTools.h"
#include "Runtime/Runtime.h"
#include "Assets/AssetManager.h"
#include "Assets/WeaponAsset.h"
#include "Audio/AudioSystem.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Physics/CharacterMotor.h"
#include "Platform/Input.h"
#include "Scripting/GDScript.h"
#include <sstream>

namespace strata {

Runtime::Runtime() {
    m_scripts.SetPhysics(&m_physics);
    m_physics.SetCallback([this](const CollisionEvent& e) { OnCollision(e); });
}

void Runtime::OnCollision(const CollisionEvent& e) {
    m_scripts.OnCollision(e.a, e.b);
    if (!e.trigger) return;
    FireEntityTrigger(e.a, e.b);
    FireEntityTrigger(e.b, e.a);
}

void Runtime::FireEntityTrigger(GameObject* trigger, GameObject* activator) {
    if (!trigger || !activator) return;
    auto* io = trigger->Get<EntityIOComponent>();
    if (!io || !io->trigger || !io->enabled) return;
    if (io->fired && io->fireOnce) return;
    bool triggerCollider = (trigger->Get<BoxCollider>() && trigger->Get<BoxCollider>()->isTrigger) ||
                           (trigger->Get<SphereCollider>() && trigger->Get<SphereCollider>()->isTrigger);
    if (!triggerCollider) return;
    io->fired = true;
    FireEntityOutputs(trigger, "OnStartTouch", activator);
    FireEntityOutputs(trigger, "OnTrigger", activator);
}

void Runtime::FireEntityOutputs(GameObject* source, const std::string& event, GameObject* activator) {
    auto* io = source ? source->Get<EntityIOComponent>() : nullptr;
    if (!io || !m_scene) return;
    for (const auto& out : io->outputs) {
        if (!out.event.empty() && out.event != event) continue;
        std::string targetName = out.target;
        GameObject* target = nullptr;
        if (targetName == "!self") target = source;
        else if (targetName == "!activator") target = activator;
        else target = m_scene->Find(targetName);
        if (!target) continue;
        if (out.delay > 0.0f) {
            m_pendingIO.push_back({out.delay, target->name, out.input, out.parameter});
        } else {
            ApplyEntityInput(target, out.input, out.parameter);
        }
    }
}

void Runtime::ApplyEntityInput(GameObject* target, const std::string& input, const std::string& parameter) {
    if (!target) return;
    if (input == "Enable") target->active = true;
    else if (input == "Disable") target->active = false;
    else if (input == "Kill" || input == "Destroy") m_scene->QueueDestroy(target);
    else if (input == "TurnOn" || input == "TurnOff") {
        if (auto* light = target->Get<LightComponent>()) light->enabled = input == "TurnOn";
    } else if (input == "SetVelocity" || input == "AddVelocity" || input == "SetAngularVelocity") {
        auto* rb = target->Get<Rigidbody>();
        if (!rb) return;
        std::stringstream ss(parameter);
        Vec3 v;
        if (ss >> v.x >> v.y >> v.z) {
            if (input == "AddVelocity") rb->velocity += v;
            else if (input == "SetAngularVelocity") rb->angularVelocity = v;
            else rb->velocity = v;
        }
    } else if (input == "SetPosition") {
        std::stringstream ss(parameter);
        Vec3 v;
        if (ss >> v.x >> v.y >> v.z) target->transform.position = v;
    } else if (input == "LoadScene" || input == "ChangeLevel" || input == "EndChapter") {
        m_requestedScene = parameter.empty() ? m_scene->settings.nextScene : parameter;
    }
}

void Runtime::UpdatePendingIO(float dt) {
    if (m_pendingIO.empty() || !m_scene) return;
    for (auto& p : m_pendingIO) p.delay -= dt;
    for (auto it = m_pendingIO.begin(); it != m_pendingIO.end();) {
        if (it->delay <= 0.0f) {
            ApplyEntityInput(m_scene->Find(it->target), it->input, it->parameter);
            it = m_pendingIO.erase(it);
        } else ++it;
    }
}

// Use key: raycast from the primary camera and fire "OnUse" on the nearest
// interactable Entity I/O object (or ancestor of the object hit) within range.
bool Runtime::Use() {
    if (!m_scene) return false;
    GameObject* cam = m_scene->FindPrimaryCamera();
    if (!cam) return false;
    Ray r{cam->transform.WorldPosition(), SafeNormalize(cam->transform.Forward())};
    RaycastHit hit;
    const GameObject* self = nullptr;   // don't "use" the player's own body
    for (GameObject* p = cam; p && !self; p = p->transform.parent)
        if (p->Get<CharacterController>()) self = p;
    if (!m_physics.Raycast(*m_scene, r, 50.0f, hit, self) || !hit.object) return false;
    for (GameObject* o = hit.object; o; o = o->transform.parent) {
        auto* io = o->Get<EntityIOComponent>();
        if (!io || !io->interactable || !io->enabled) continue;
        if (hit.distance > io->useRange) return false;
        if (io->fired && io->fireOnce) return false;
        io->fired = true;
        FireEntityOutputs(o, "OnUse", cam);
        return true;
    }
    return false;
}

bool Runtime::RunScriptFile(const std::string& path, std::string* error) {
    fs::Path resolved = AssetManager::Get().Resolve(path);
    if (!fs::IsFile(resolved)) {
        if (error) *error = "script not found: " + path;
        return false;
    }
    std::string code = fs::ReadText(resolved);
    std::string ext = fs::Extension(resolved);
    if ((ext == "gd" || ext == "gds") && !IsLuaBytecode(code)) {
        std::string translateError;
        code = GDScriptToLua(code, &translateError);
        if (!translateError.empty()) {
            if (error) *error = translateError;
            return false;
        }
    }
    return m_scripts.RunString(code, error);
}

void Runtime::Start(Scene& scene) {
    m_scene = &scene;
    m_paused = false;
    m_menu = nullptr;
    m_menuOpen = false;
    m_pendingIO.clear();
    m_requestedScene.clear();
    m_quitRequested = false;
    m_noclipApplied = false;
    m_cheats.noclip = false;
    ResolveSceneWeapons(scene);
    for (auto& o : scene.Objects())
        if (auto* io = o->Get<EntityIOComponent>()) io->fired = false;
    for (auto& o : scene.Objects()) {
        if (auto* menu = o->Get<MenuComponent>()) {
            m_menu = menu;
            if (menu->startOpen) m_menuOpen = true;
            break;
        }
    }
    if (auto* player = scene.Find("Player")) {
        Vec3 start(scene.settings.chapterStartX, scene.settings.chapterStartY, scene.settings.chapterStartZ);
        if (LengthSq(start) > 1e-6f) player->transform.position = start;
    }
    m_physics.Reset();
    for (auto& o : scene.Objects())
        if (auto* rb = o->Get<Rigidbody>()) rb->velocity = {};
    m_scripts.Start(scene);
    if (m_menu && !m_menu->customScriptPath.empty()) {
        std::string menuError;
        if (!RunScriptFile(m_menu->customScriptPath, &menuError))
            STRATA_ERROR("Menu script '{}': {}", m_menu->customScriptPath, menuError);
    }
    for (auto& o : scene.Objects()) {
        if (auto* pe = o->Get<ParticleEmitter>()) { pe->particles.clear(); pe->emitTimer = pe->playTime = 0; pe->playing = pe->enabled && pe->playOnAwake; }
        if (auto* an = o->Get<Animator>()) { an->Rewind(); an->playing = an->enabled && an->playOnAwake; }
    }
    auto& audio = AudioSystem::Get();
    for (auto& o : scene.Objects())
        if (auto* a = o->Get<AudioSource>(); a && a->enabled && a->playOnAwake && o->ActiveInHierarchy())
            audio.Play(*a, o->transform.WorldPosition());
}

void Runtime::Stop() {
    if (!m_scene) return;
    AudioSystem::Get().StopAll(*m_scene);
    m_scripts.Stop(m_scene);
    m_menu = nullptr;
    m_menuOpen = false;
    m_pendingIO.clear();
    m_scene = nullptr;
}

void Runtime::UpdateEffects(float dt) {
    for (auto& o : m_scene->Objects()) {
        if (!o->ActiveInHierarchy()) continue;
        if (auto* an = o->Get<Animator>(); an && an->enabled && an->playing) {
            an->Advance(dt);
            Vec3 pos, euler, scl;
            if (an->Evaluate(an->time, pos, euler, scl)) {
                o->transform.position = pos;
                o->transform.euler = euler;
                o->transform.scale = scl;
            }
        }
        if (auto* pe = o->Get<ParticleEmitter>(); pe && pe->enabled)
            pe->Update(dt, o->transform.WorldPosition(), o->transform.WorldRotation());
    }
}

void Runtime::SyncAudio() {
    auto& audio = AudioSystem::Get();
    if (!audio.Available()) return;
    if (GameObject* cam = m_scene->FindPrimaryCamera()) {
        Quat q = cam->transform.WorldRotation();
        audio.SetListener(cam->transform.WorldPosition(), q.Forward(), q * Vec3(0, 1, 0));
    }
    for (auto& o : m_scene->Objects())
        if (auto* a = o->Get<AudioSource>(); a && a->runtimeSource)
            audio.UpdateSource(*a, o->transform.WorldPosition());
}

void Runtime::SetNoclip(bool on) {
    m_cheats.noclip = on;
    if (!on && m_noclipApplied && m_scene) {
        if (GameObject* p = m_scene->Find("Player")) {
            if (auto* cc = p->Get<CharacterController>()) {
                cc->mode = m_savedMode;
                cc->velocity = Vec3(0, 0, 0);
            } else if (auto* rb = p->Get<Rigidbody>()) {
                rb->useGravity = m_savedGravity;
                rb->collisionMask = m_savedMask;
                rb->velocity = Vec3(0, 0, 0);
            }
        }
        m_noclipApplied = false;
    }
}

// Kinematic character controllers: input, movement and camera, before weapons and
// physics so both see this frame's player and camera transforms.
void Runtime::UpdateCharacters(float dt) {
    for (auto& o : m_scene->Objects()) {
        auto* cc = o->Get<CharacterController>();
        if (!cc || !cc->enabled || o->pendingDestroy || !o->ActiveInHierarchy()) continue;
        if (cc->readInput) CharacterMotor::ReadInput(*cc, dt);
        CharacterMotor::Update(*m_scene, *cc, dt);
        CharacterMotor::UpdateCamera(*m_scene, *cc);
    }
}

// Flies the Player body along the camera. Runs before physics, so it overrides whatever the
// controller script set last frame; gravity and collisions are off while it is active.
void Runtime::ApplyNoclip(float dt) {
    (void)dt;
    if (!m_cheats.noclip) return;
    if (!m_cheats.enabled) { SetNoclip(false); return; }
    GameObject* p = m_scene->Find("Player");
    if (auto* cc = p ? p->Get<CharacterController>() : nullptr) {
        if (!m_noclipApplied) {
            m_savedMode = cc->mode;
            m_noclipApplied = true;
        }
        cc->mode = CharacterMode::Spectator;
        return;
    }
    auto* rb = p ? p->Get<Rigidbody>() : nullptr;
    if (!rb) return;
    if (!m_noclipApplied) {
        m_savedGravity = rb->useGravity;
        m_savedMask = rb->collisionMask;
        m_noclipApplied = true;
    }
    rb->useGravity = false;
    rb->collisionMask = 0;
    Vec3 fwd(0, 0, -1);
    Vec3 right(1, 0, 0);
    if (GameObject* cam = m_scene->FindPrimaryCamera()) {
        fwd = SafeNormalize(cam->transform.Forward());
        right = SafeNormalize(Cross(fwd, Vec3(0, 1, 0)));
    }
    Vec3 v(0, 0, 0);
    if (Input::IsKeyDown(Key::W)) v = v + fwd;
    if (Input::IsKeyDown(Key::S)) v = v - fwd;
    if (Input::IsKeyDown(Key::D)) v = v + right;
    if (Input::IsKeyDown(Key::A)) v = v - right;
    if (Input::IsKeyDown(Key::Space)) v = v + Vec3(0, 1, 0);
    if (Input::IsKeyDown(Key::LeftControl)) v = v - Vec3(0, 1, 0);
    float speed = m_cheats.noclipSpeed * (Input::IsKeyDown(Key::LeftShift) ? 3.0f : 1.0f);
    rb->velocity = Length(v) > 0.0001f ? SafeNormalize(v) * speed : Vec3(0, 0, 0);
}

void Runtime::Update(float dt, bool stepOnce) {
    if (!m_scene) return;
    if (m_menuOpen) {
        if (Input::IsKeyPressed(Key::Escape)) m_menuOpen = false;
        return;
    }
    if (m_paused && !stepOnce) return;
    float stepDt = stepOnce ? m_scene->settings.fixedTimestep : dt;
    ApplyNoclip(stepDt);
    UpdateCharacters(stepDt);
    m_weapons.Update(*m_scene, m_physics, stepDt);
    {
        TimerScope ts("physics");
        if (stepOnce) m_physics.Step(*m_scene, m_scene->settings.fixedTimestep);
        else m_physics.Update(*m_scene, dt);
    }
    {
        TimerScope ts("scripts");
        m_scripts.Update(*m_scene, stepOnce ? m_scene->settings.fixedTimestep : dt);
    }
    {
        std::string next;
        if (m_scripts.TakeSceneRequest(next)) m_requestedScene = next;
        if (m_scripts.TakeQuitRequest()) m_quitRequested = true;
    }
    UpdateEffects(stepDt);
    if (Input::IsKeyPressed(Key::E)) Use();
    UpdatePendingIO(stepDt);
    m_scene->FlushDestroyed();
    SyncAudio();
}

} // namespace strata
