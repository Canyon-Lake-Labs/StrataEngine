// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Json.h"
#include "Core/UUID.h"
#include "Renderer/Material.h"
#include <memory>
#include <string>
#include <vector>

namespace strata {

class GameObject;
class Mesh;

enum class ComponentType {
    MeshRenderer, Camera, Light, Rigidbody, BoxCollider, SphereCollider, AudioSource, Script,
    Weapon, Menu, EntityIO, Displacement, MeshCollider, Joint, ParticleEmitter, Animator,
    CharacterController, Count
};

class Component {
public:
    virtual ~Component() = default;
    virtual ComponentType Type() const = 0;
    virtual const char* TypeName() const = 0;
    virtual Json ToJson() const = 0;
    virtual void FromJson(const Json& j) = 0;
    virtual std::unique_ptr<Component> Clone() const = 0;

    GameObject* owner = nullptr;
    bool enabled = true;
};

const char* ComponentTypeName(ComponentType t);
bool ComponentTypeFromName(const std::string& name, ComponentType& out);
std::unique_ptr<Component> CreateComponent(ComponentType t);

// ---------------------------------------------------------------------------
class MeshRenderer : public Component {
public:
    ComponentType Type() const override { return ComponentType::MeshRenderer; }
    const char* TypeName() const override { return "MeshRenderer"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    std::string meshPath = "builtin:cube";   // builtin:cube|sphere|cylinder|plane or .obj path
    Material material;
    bool castShadows = true;
    bool receiveShadows = true;
    bool doubleSided = false;   // two-sided rasterization (no backface culling); same mesh, no extra geometry
};

class CameraComponent : public Component {
public:
    ComponentType Type() const override { return ComponentType::Camera; }
    const char* TypeName() const override { return "Camera"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    float fovDeg = 60.0f, nearZ = 0.1f, farZ = 500.0f, orthoSize = 5.0f;
    bool orthographic = false;
    bool primary = true;
};

enum class LightType { Directional = 0, Point = 1, Spot = 2 };

class LightComponent : public Component {
public:
    ComponentType Type() const override { return ComponentType::Light; }
    const char* TypeName() const override { return "Light"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    LightType lightType = LightType::Point;
    Vec3 color = {1, 1, 1};
    float intensity = 1.0f;
    float range = 12.0f;
    float spotAngleDeg = 40.0f;
    bool castShadows = false;
};

class Rigidbody : public Component {
public:
    ComponentType Type() const override { return ComponentType::Rigidbody; }
    const char* TypeName() const override { return "Rigidbody"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    float mass = 1.0f;
    bool isStatic = false;      // immovable, participates in collisions
    bool useGravity = true;
    float gravityScale = 1.0f;   // multiplies scene gravity (when useGravity)
    float drag = 0.05f;
    float restitution = 0.3f;
    float friction = 0.4f;
    float angularDrag = 0.15f;
    bool lockRotation = false;
    uint32_t collisionMask = 0xFFFFFFFFu;   // layers this body collides with

    // Runtime state. angularVelocity is in degrees per second; tilt is applied
    // by the physics step so objects can roll/pitch/yaw instead of only moving
    // vertically. The initial value is serialized so tilted props survive save.
    Vec3 velocity;
    Vec3 angularVelocity;
};

class BoxCollider : public Component {
public:
    ComponentType Type() const override { return ComponentType::BoxCollider; }
    const char* TypeName() const override { return "BoxCollider"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    Vec3 center;
    Vec3 size = {1, 1, 1};   // local size, multiplied by world scale
    bool isTrigger = false;
};

class SphereCollider : public Component {
public:
    ComponentType Type() const override { return ComponentType::SphereCollider; }
    const char* TypeName() const override { return "SphereCollider"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    Vec3 center;
    float radius = 0.5f;     // local radius, multiplied by max world scale axis
    bool isTrigger = false;
};

class MeshCollider : public Component {
public:
    ComponentType Type() const override { return ComponentType::MeshCollider; }
    const char* TypeName() const override { return "MeshCollider"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    std::string meshPath = "builtin:cube";
    Vec3 center;
    bool isTrigger = false;
};

// Physics constraint between this body and another (or the world). Solved inside the
// physics step. Ball: shared anchor point. Hinge: shared anchor + shared axis (free spin
// about it, optional angle limits). Fixed: ball + no relative rotation.
enum class JointType { Ball, Hinge, Fixed };
class Joint : public Component {
public:
    ComponentType Type() const override { return ComponentType::Joint; }
    const char* TypeName() const override { return "Joint"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    JointType jointType = JointType::Hinge;
    std::string connected;          // other object's name; empty = anchored to the world
    Vec3 anchor;                    // in this object's local space
    Vec3 axis = {0, 1, 0};          // hinge axis in this object's local space
    bool useLimits = false;         // hinge only
    float minAngle = -45.0f, maxAngle = 45.0f;   // degrees, about the hinge axis

    // Runtime reference frame captured by the first physics step (not serialized).
    bool initialized = false;
    Vec3 anchorB;                   // anchor in the connected body's local space
    Vec3 axisB;                     // hinge axis in the connected body's local space
    Vec3 worldAnchor, worldAxis;    // used when anchored to the world
    Vec3 refA, refB;                // hinge-limit reference direction in each body's local space
    Quat relRot;                    // initial relative rotation (fixed joints)
};

// CPU-simulated particle emitter. Particles are drawn as small emissive spheres.
struct Particle { Vec3 pos, vel; float age = 0, life = 1, size = 0.1f; };
class ParticleEmitter : public Component {
public:
    ComponentType Type() const override { return ComponentType::ParticleEmitter; }
    const char* TypeName() const override { return "ParticleEmitter"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    float rate = 20.0f;             // particles per second
    float lifetime = 1.5f;
    float speed = 3.0f;
    float speedJitter = 0.3f;       // 0..1 fraction of speed
    float spreadDeg = 25.0f;        // cone half-angle around the object's forward axis
    float gravity = -4.0f;          // world-space y acceleration
    float startSize = 0.15f, endSize = 0.02f;
    Vec3 startColor = {1.0f, 0.8f, 0.2f}, endColor = {0.9f, 0.1f, 0.0f};
    int maxParticles = 200;
    bool loop = true;
    float duration = 2.0f;          // when !loop: seconds of emission after Play
    bool playOnAwake = true;

    // Runtime state (not serialized).
    std::vector<Particle> particles;
    bool playing = false;
    float emitTimer = 0, playTime = 0;
    uint32_t rng = 0x9E3779B9u;

    void Play() { playing = true; playTime = 0; }
    void Stop() { playing = false; }
    void Burst(int n, const Vec3& pos, const Quat& rot);
    void Update(float dt, const Vec3& pos, const Quat& rot);
    float Rand01();
};

// Keyframe animation of the object's local transform. Interpolates linearly between
// the keys (shortest-arc not applied: euler angles are lerped, as authored).
struct AnimKey { float time = 0; Vec3 position, euler, scale = {1, 1, 1}; };
class Animator : public Component {
public:
    ComponentType Type() const override { return ComponentType::Animator; }
    const char* TypeName() const override { return "Animator"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    std::vector<AnimKey> keys;      // sorted by time
    bool loop = true;
    bool pingPong = false;
    bool playOnAwake = true;
    float speed = 1.0f;
    bool smooth = false;            // smoothstep easing between keys

    // Runtime state.
    bool playing = false;
    float time = 0;
    bool reversed = false;

    float Length() const { return keys.empty() ? 0.0f : keys.back().time; }
    void Play() { playing = true; }
    void Stop() { playing = false; }
    void Rewind() { time = 0; reversed = false; }
    // Evaluates the pose at `t`; returns false when there are no keys.
    bool Evaluate(float t, Vec3& pos, Vec3& euler, Vec3& scale) const;
    void Advance(float dt);
};

class AudioSource : public Component {
public:
    ComponentType Type() const override { return ComponentType::AudioSource; }
    const char* TypeName() const override { return "AudioSource"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    std::string clipPath;
    float volume = 1.0f;
    float pitch = 1.0f;
    bool loop = false;
    bool playOnAwake = true;
    bool spatial = true;
    float minDistance = 1.0f, maxDistance = 25.0f;

    unsigned int runtimeSource = 0;   // OpenAL source handle while playing
};

class ScriptComponent : public Component {
public:
    ComponentType Type() const override { return ComponentType::Script; }
    const char* TypeName() const override { return "Script"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    std::string scriptPath;   // project-relative .lua, .gd or .gds path
    int runtimeEnvRef = -1;   // Lua registry ref (runtime only)
    bool failed = false;
    std::string lastError;
};

enum class WeaponKind { Hitscan = 0, Projectile = 1, PhysicsGun = 2, Melee = 3 };

// A named viewmodel animation stage. Stages are interpolated in order, so a
// weapon can move through "animation1", "animation2", ... instead of snapping.
struct ViewmodelStage {
    std::string name = "animation1";
    Vec3 offset;                     // additive to the base viewmodel offset
    Vec3 rotation;                   // additive Euler degrees
    Vec3 scale = {1, 1, 1};          // multiplied with the base scale
    float duration = 0.08f;          // seconds at animationSpeed
    float nearT = 0.98f;             // advance when this fraction of the move is reached
};

// Source-style weapon data: the editor fields mirror the useful parts of a
// Source weapon script (viewmodel, world model, clip, cycle time, spread,
// impulse) and add the physics-gun controls used by Garry's Mod-style tools.
class WeaponComponent : public Component {
public:
    ComponentType Type() const override { return ComponentType::Weapon; }
    const char* TypeName() const override { return "Weapon"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    // Project-relative .strweapon this weapon's stats come from. Empty = stats
    // live only in the scene (legacy). The scene fields stay as the cached
    // fallback when the asset is missing or invalid.
    std::string weaponAssetPath;
    std::string printName = "Rifle";
    WeaponKind kind = WeaponKind::Hitscan;
    std::string viewModelPath = "builtin:viewmodel_rifle";
    std::string worldModelPath;
    int slot = 1;
    bool automatic = true;
    float cycleTime = 0.11f;       // seconds between shots
    float damage = 12.0f;
    float range = 120.0f;
    float spreadDeg = 0.35f;
    int pellets = 1;
    float projectileSpeed = 35.0f;
    float projectileRadius = 0.12f;
    float projectileGravity = 1.0f;
    float impulse = 9.0f;
    int clipSize = 30;
    int defaultClip = 30;
    int reserveAmmo = 90;
    bool infiniteAmmo = false;
    float reloadTime = 1.8f;
    float recoil = 1.4f;
    float viewKick = 0.035f;
    Vec3 viewModelOffset = {0.20f, -0.20f, 0.55f};
    Vec3 viewModelRotation = {0.0f, 0.0f, 0.0f};
    Vec3 viewModelScale = {0.16f, 0.16f, 0.16f};
    float viewModelFov = 54.0f;

    // Modular fire animation. If usePrebuiltFire is true (or no stages exist),
    // the viewmodel raises from below the player and returns; otherwise it
    // interpolates through the named stages.
    bool usePrebuiltFire = true;
    bool returnToNormal = true;
    float animationSpeed = 1.0f;
    float returnSpeed = 1.0f;
    float returnDuration = 0.10f;
    float prebuiltRaise = 0.24f;
    float prebuiltDuration = 0.12f;
    std::vector<ViewmodelStage> fireStages;

    Vec3 muzzleOffset = {0.0f, 0.02f, -0.52f};
    float grabDistance = 9.0f;
    float grabForce = 1100.0f;
    float grabDamping = 22.0f;
    float grabTorque = 75.0f;
    float throwImpulse = 14.0f;
    bool grabWhileHolding = true;
    Vec3 beamColor = {0.25f, 0.75f, 1.0f};
    bool crosshair = true;

    // Runtime-only state. Not serialized.
    float cooldown = 0.0f;
    float runtimeKick = 0.0f;
    bool reloading = false;
    float reloadTimer = 0.0f;
    int ammoInClip = 30;
    UUID grabbed;
    bool grabbing = false;
};

struct MenuButton {
    std::string label = "Resume";
    std::string action = "resume";   // resume | quit | restart | load_scene | run_script
    std::string argument;            // scene path or script path
};

struct EntityOutput {
    std::string event = "OnStartTouch";
    std::string target;
    std::string input = "Enable";
    std::string parameter;
    float delay = 0.0f;
    bool once = false;
};

// Minimal Source-style entity I/O. A trigger entity fires its outputs when a
// non-trigger body enters its collider; inputs are resolved by targetname.
class EntityIOComponent : public Component {
public:
    ComponentType Type() const override { return ComponentType::EntityIO; }
    const char* TypeName() const override { return "Entity I/O"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    std::string targetName;
    bool trigger = true;
    bool fireOnce = false;
    bool interactable = false;   // fires "OnUse" when the player presses E while looking at it
    float useRange = 3.0f;
    std::vector<EntityOutput> outputs;

    bool fired = false;   // runtime only
};

// A height-field terrain/displacement surface. It generates a subdivided mesh
// from `heights`; the renderer uploads it lazily. This is a practical terrain
// surface, not Source's per-face displacement sewing/painting system.
class DisplacementComponent : public Component {
public:
    DisplacementComponent();
    ~DisplacementComponent() override;
    ComponentType Type() const override { return ComponentType::Displacement; }
    const char* TypeName() const override { return "Displacement"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    int resolution = 17;
    float sizeX = 16.0f;
    float sizeZ = 16.0f;
    float heightScale = 2.0f;
    std::vector<float> heights;
    Material material;

    void EnsureMesh();
    Mesh* GetMesh() const { return mesh.get(); }
    void MarkDirty() { dirty = true; }

private:
    std::shared_ptr<Mesh> mesh;
    bool dirty = true;
};

// Data-driven game menu. `useDefault` gives the Strata Engine default shell;
// turning it off lets the menu be built in the Inspector. A custom script can
// still be opened/edited in the Script Editor for action logic.
class MenuComponent : public Component {
public:
    ComponentType Type() const override { return ComponentType::Menu; }
    const char* TypeName() const override { return "Menu"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    bool useDefault = true;
    bool startOpen = true;
    std::string title = "STRATA ENGINE";
    std::string subtitle = "Canyon Lake Labs";
    std::string customScriptPath;
    std::vector<MenuButton> buttons;
    std::vector<MenuButton> chapters;
};

enum class CharacterMode { FirstPerson, ThirdPerson, TopDown, FreeFly, Spectator, Custom, Count };
const char* CharacterModeName(CharacterMode m);

// Kinematic capsule character driven by CharacterMotor (Physics/CharacterMotor.h).
// `center` is the capsule center relative to the object's origin (feet at center.y - height/2).
// Physics treats the owner as a kinematic obstacle; a Rigidbody on it is not simulated.
class CharacterController : public Component {
public:
    ComponentType Type() const override { return ComponentType::CharacterController; }
    const char* TypeName() const override { return "CharacterController"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    CharacterMode mode = CharacterMode::FirstPerson;
    bool readInput = true;          // false: scripts drive it through moveInput / RequestJump

    // Movement (m/s, m/s^2).
    float walkSpeed = 4.5f;
    float sprintSpeed = 7.5f;
    float crouchSpeed = 2.2f;
    float acceleration = 60.0f;
    float deceleration = 50.0f;
    float airAcceleration = 12.0f;
    float groundFriction = 8.0f;
    float airFriction = 0.1f;
    float flySpeed = 10.0f;

    // Jumping and falling.
    float jumpHeight = 1.2f;
    float gravity = 22.0f;          // m/s^2 downward; independent of the scene gravity
    float maxFallSpeed = 40.0f;
    float coyoteTime = 0.12f;
    float jumpBuffer = 0.12f;
    float jumpCutMultiplier = 0.5f; // upward speed kept when jump is released early (1 = off)
    int maxAirJumps = 0;

    // Ground handling.
    float maxSlope = 50.0f;         // degrees
    float stepHeight = 0.35f;
    float snapDistance = 0.3f;
    float skinWidth = 0.015f;
    bool respawnOnFall = true;      // teleport back to the start position below fallResetY
    float fallResetY = -50.0f;

    // Capsule.
    float radius = 0.35f;
    float height = 1.8f;
    Vec3 center = Vec3(0, 0.9f, 0);
    uint32_t collisionMask = 0xFFFFFFFFu;

    // Camera.
    float mouseSensitivity = 0.12f; // degrees per pixel (the player setting scales it again)
    float minPitch = -85.0f;
    float maxPitch = 85.0f;
    float lookSmoothing = 0.0f;     // seconds; 0 = raw
    float eyeHeight = 1.62f;        // camera height above the capsule's feet (first person)
    Vec3 cameraOffset = Vec3(0.0f, 0.4f, 4.0f);   // third person: (right, up, back)
    float topDownHeight = 14.0f;
    std::string cameraName;         // camera to drive; empty = first Camera child, else primary camera

    // Debug: draw the capsule, ground probe, contacts and velocity, and show a readout
    // in play (also for every controller with the cl_showcontroller console command).
    bool showDebug = false;

    // Runtime state (not serialized).
    Vec3 velocity;
    float yaw = 0, pitch = 0;       // degrees, smoothed
    float targetYaw = 0, targetPitch = 0;
    bool grounded = false;
    Vec3 groundNormal = Vec3(0, 1, 0);
    float slopeAngle = 0;
    GameObject* groundObject = nullptr;
    bool hitWall = false, hitCeiling = false, steppedUp = false, snapped = false;
    static constexpr int kMaxContacts = 8;
    int contactCount = 0;
    Vec3 contactPoints[kMaxContacts];
    Vec3 contactNormals[kMaxContacts];
    Vec3 inputDir;                  // world-space wish direction (unit or zero)
    Vec2 moveInput;                 // x = right, y = forward, each -1..1
    bool sprintInput = false, crouchInput = false, jumpHeld = false;
    float verticalInput = 0;        // fly modes: +1 up, -1 down
    float timeSinceGrounded = 1e3f;
    float timeSinceJumpPressed = 1e3f;
    int airJumpsUsed = 0;
    bool jumping = false;
    bool initialized = false;
    float accumulator = 0;
    float lastStepDt = 0;
    int lastSubsteps = 0;
    Vec3 actualVelocity;            // measured position change / frame time
    Vec3 lastPosition;
    Vec3 probeStart, probeEnd;      // last ground probe (debug draw)
    Vec3 spawnPosition;             // world position when play started (fall reset target)

    void RequestJump() { timeSinceJumpPressed = 0; }
    void ResetRuntime();
};

} // namespace strata
