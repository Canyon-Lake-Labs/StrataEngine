// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Scene/GameObject.h"
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <string>

namespace strata {

struct SceneSettings {
    // Physics
    Vec3 gravity = {0, -9.81f, 0};
    bool floorEnabled = false;
    float floorY = 0.0f;
    float floorRestitution = 0.2f;
    float floorFriction = 0.6f;
    float fixedTimestep = 1.0f / 60.0f;
    int solverIterations = 4;
    // Environment
    Vec3 ambient = {0.25f, 0.27f, 0.32f};
    Vec3 skyTop = {0.18f, 0.32f, 0.55f};
    Vec3 skyHorizon = {0.72f, 0.80f, 0.88f};
    Vec3 skyGround = {0.20f, 0.20f, 0.22f};
    float fogDensity = 0.0015f;
    Vec3 fogColor = {0.62f, 0.72f, 0.82f};
    float environmentIntensity = 0.45f;
    // Campaign metadata. Chapter numbers are explicit so 1, 1.1, 2, 2.1 etc.
    // can be linked without relying on filename order.
    int chapterNumber = 0;
    std::string chapterTitle;
    float chapterStartX = 0.0f, chapterStartY = 0.0f, chapterStartZ = 0.0f;
    std::string nextScene;
    int nextChapter = 0;
};

class Scene {
public:
    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    std::string name = "Untitled";
    std::string filePath;             // empty if never saved
    SceneSettings settings;

    // --- Lifetime
    GameObject* CreateObject(const std::string& name, GameObject* parent = nullptr);
    GameObject* CreatePrimitive(const std::string& kind, const std::string& name = "", GameObject* parent = nullptr);
    GameObject* Duplicate(GameObject* obj);       // deep copy of the subtree; new UUIDs
    // Subtree <-> JSON object array (same per-object schema as .strscene).
    // Instantiate creates fresh UUIDs; the first entry becomes the root.
    Json SubtreeToJson(const GameObject* obj) const;
    GameObject* InstantiateObjects(const Json& objects, GameObject* rootParent = nullptr);
    void Destroy(GameObject* obj);                // immediate, recursive
    void QueueDestroy(GameObject* obj);           // deferred until FlushDestroyed()
    void FlushDestroyed();
    void Clear();

    // --- Lookup
    GameObject* Find(const std::string& name) const;
    GameObject* FindById(UUID id) const;
    const std::vector<std::unique_ptr<GameObject>>& Objects() const { return m_objects; }
    std::vector<GameObject*> Roots() const;
    size_t ObjectCount() const { return m_objects.size(); }
    std::string UniqueName(const std::string& base) const;

    // --- Hierarchy. Keeps the world position (and rotation) of the object.
    bool SetParent(GameObject* obj, GameObject* parent, int index = -1);

    // --- Selection (editor state; never serialized)
    void Select(GameObject* obj, bool additive = false);
    void ClearSelection() { m_selection.clear(); }
    bool IsSelected(const GameObject* obj) const;
    GameObject* PrimarySelection() const;
    const std::vector<UUID>& Selection() const { return m_selection; }

    // Editor-only visgroups. Hidden groups are skipped by the scene renderer
    // and picking, but are not written to the scene file.
    void SetVisgroupHidden(const std::string& name, bool hidden);
    bool IsVisgroupHidden(const GameObject& obj) const;
    std::vector<std::string> AllVisgroups() const;
    const std::unordered_set<std::string>& HiddenVisgroups() const { return m_hiddenVisgroups; }

    // --- Serialization (.strscene)
    Json ToJson() const;
    bool FromJson(const Json& j, std::string* error = nullptr);
    bool Save(const std::string& path, std::string* error = nullptr);
    bool Load(const std::string& path, std::string* error = nullptr);
    std::string Snapshot() const { return ToJson().dump(); }
    bool Restore(const std::string& snapshot);

    // Primary camera object (CameraComponent with primary flag), or any camera.
    GameObject* FindPrimaryCamera() const;

private:
    Json SerializeObject(const GameObject* o) const;
    void SerializeSubtree(const GameObject* o, Json& arr) const;
    GameObject* AddRaw(UUID id, const std::string& name);

    std::vector<std::unique_ptr<GameObject>> m_objects;
    std::unordered_map<uint64_t, GameObject*> m_byId;
    std::vector<UUID> m_selection;
    std::unordered_set<std::string> m_hiddenVisgroups;
};

} // namespace strata
