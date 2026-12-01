// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Scene/Scene.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include <algorithm>
#include <functional>
#include <unordered_set>

namespace strata {

GameObject* Scene::AddRaw(UUID id, const std::string& n) {
    auto o = std::make_unique<GameObject>(id, n);
    o->scene = this;
    GameObject* raw = o.get();
    m_byId[id.Value()] = raw;
    m_objects.push_back(std::move(o));
    return raw;
}

GameObject* Scene::CreateObject(const std::string& n, GameObject* parent) {
    UUID id = UUID::Generate();
    while (m_byId.count(id.Value())) id = UUID::Generate();
    GameObject* o = AddRaw(id, n);
    if (parent) {
        o->transform.parent = parent;
        parent->transform.children.push_back(o);
    }
    return o;
}

GameObject* Scene::CreatePrimitive(const std::string& kind, const std::string& n, GameObject* parent) {
    std::string nm = n.empty() ? UniqueName(kind) : n;
    GameObject* o = CreateObject(nm, parent);
    auto* mr = o->Add<MeshRenderer>();
    mr->meshPath = "builtin:" + kind;
    if (kind == "sphere") o->Add<SphereCollider>();
    else if (kind == "cube" || kind == "cylinder") o->Add<BoxCollider>();
    else if (kind == "plane") { auto* b = o->Add<BoxCollider>(); b->size = {1, 0.02f, 1}; }
    return o;
}

std::string Scene::UniqueName(const std::string& base) const {
    std::string b = base;
    if (!b.empty()) b[0] = (char)std::toupper((unsigned char)b[0]);
    if (!Find(b)) return b;
    for (int i = 1;; ++i) {
        std::string c = b + " (" + std::to_string(i) + ")";
        if (!Find(c)) return c;
    }
}

GameObject* Scene::Find(const std::string& n) const {
    for (auto& o : m_objects) if (o->name == n) return o.get();
    return nullptr;
}

GameObject* Scene::FindById(UUID id) const {
    auto it = m_byId.find(id.Value());
    return it == m_byId.end() ? nullptr : it->second;
}

std::vector<GameObject*> Scene::Roots() const {
    std::vector<GameObject*> r;
    for (auto& o : m_objects) if (!o->transform.parent) r.push_back(o.get());
    return r;
}

void Scene::Destroy(GameObject* obj) {
    if (!obj) return;
    auto kids = obj->transform.children;   // copy: recursion mutates the list
    for (auto* c : kids) Destroy(c);
    if (obj->transform.parent) {
        auto& sib = obj->transform.parent->transform.children;
        sib.erase(std::remove(sib.begin(), sib.end(), obj), sib.end());
    }
    m_selection.erase(std::remove(m_selection.begin(), m_selection.end(), obj->id), m_selection.end());
    m_byId.erase(obj->id.Value());
    m_objects.erase(std::remove_if(m_objects.begin(), m_objects.end(),
                                   [&](auto& p) { return p.get() == obj; }), m_objects.end());
}

void Scene::QueueDestroy(GameObject* obj) {
    if (!obj) return;
    obj->pendingDestroy = true;
}

void Scene::FlushDestroyed() {
    std::vector<GameObject*> dead;
    for (auto& o : m_objects) if (o->pendingDestroy) dead.push_back(o.get());
    for (auto* d : dead) {
        // May already have been removed as a child of an earlier entry.
        if (FindById(d->id) == d) Destroy(d);
    }
}

void Scene::Clear() {
    m_objects.clear();
    m_byId.clear();
    m_selection.clear();
}

bool Scene::SetParent(GameObject* obj, GameObject* parent, int index) {
    if (!obj || obj == parent) return false;
    if (parent && (parent->IsDescendantOf(obj))) return false;   // would create a cycle
    Mat4 world = obj->transform.WorldMatrix();
    Quat wrot = obj->transform.WorldRotation();
    Vec3 wscale = obj->transform.WorldScale();
    if (obj->transform.parent) {
        auto& sib = obj->transform.parent->transform.children;
        sib.erase(std::remove(sib.begin(), sib.end(), obj), sib.end());
    }
    obj->transform.parent = parent;
    if (parent) {
        auto& kids = parent->transform.children;
        if (index < 0 || index > (int)kids.size()) kids.push_back(obj);
        else kids.insert(kids.begin() + index, obj);
        obj->transform.SetWorldPosition(world.TransformPoint({0, 0, 0}));
        obj->transform.SetWorldRotation(wrot);
        Vec3 ps = parent->transform.WorldScale();
        obj->transform.scale = {ps.x != 0 ? wscale.x / ps.x : wscale.x,
                                ps.y != 0 ? wscale.y / ps.y : wscale.y,
                                ps.z != 0 ? wscale.z / ps.z : wscale.z};
    } else {
        obj->transform.position = world.TransformPoint({0, 0, 0});
        obj->transform.euler = wrot.ToEulerDegrees();
        obj->transform.scale = wscale;
    }
    return true;
}

// --- Selection ---------------------------------------------------------------
void Scene::Select(GameObject* obj, bool additive) {
    if (!additive) m_selection.clear();
    if (!obj) return;
    auto it = std::find(m_selection.begin(), m_selection.end(), obj->id);
    if (it == m_selection.end()) m_selection.push_back(obj->id);
    else if (additive) m_selection.erase(it);
}
bool Scene::IsSelected(const GameObject* obj) const {
    return obj && std::find(m_selection.begin(), m_selection.end(), obj->id) != m_selection.end();
}
GameObject* Scene::PrimarySelection() const {
    return m_selection.empty() ? nullptr : FindById(m_selection.back());
}

void Scene::SetVisgroupHidden(const std::string& name, bool hidden) {
    if (name.empty()) return;
    if (hidden) m_hiddenVisgroups.insert(name);
    else m_hiddenVisgroups.erase(name);
}

bool Scene::IsVisgroupHidden(const GameObject& obj) const {
    for (const auto& g : obj.visgroups)
        if (m_hiddenVisgroups.count(g)) return true;
    return false;
}

std::vector<std::string> Scene::AllVisgroups() const {
    std::vector<std::string> out;
    for (const auto& o : m_objects)
        for (const auto& g : o->visgroups)
            if (std::find(out.begin(), out.end(), g) == out.end()) out.push_back(g);
    std::sort(out.begin(), out.end());
    return out;
}

GameObject* Scene::FindPrimaryCamera() const {
    GameObject* any = nullptr;
    for (auto& o : m_objects) {
        auto* c = o->Get<CameraComponent>();
        if (!c || !o->ActiveInHierarchy()) continue;
        if (c->primary) return o.get();
        if (!any) any = o.get();
    }
    return any;
}

// --- Serialization -----------------------------------------------------------
Json Scene::SerializeObject(const GameObject* o) const {
    Json j;
    j["id"] = o->id.ToString();
    j["name"] = o->name;
    j["parent"] = o->transform.parent ? o->transform.parent->id.ToString() : "";
    j["active"] = o->active;
    j["visible"] = o->visible;
    j["isFolder"] = o->isFolder;
    j["layer"] = o->layer;
    j["visgroups"] = o->visgroups;
    j["position"] = strata::ToJson(o->transform.position);
    j["rotation"] = strata::ToJson(o->transform.euler);
    j["scale"] = strata::ToJson(o->transform.scale);
    Json comps = Json::array();
    for (auto& c : o->components) {
        Json cj = c->ToJson();
        cj["type"] = c->TypeName();
        cj["enabled"] = c->enabled;
        comps.push_back(std::move(cj));
    }
    j["components"] = std::move(comps);
    return j;
}

Json Scene::ToJson() const {
    Json j;
    j["format"] = "strscene";
    j["version"] = 1;
    j["name"] = name;
    Json s;
    s["gravity"] = strata::ToJson(settings.gravity);
    s["floorEnabled"] = settings.floorEnabled;
    s["floorY"] = settings.floorY;
    s["floorRestitution"] = settings.floorRestitution;
    s["floorFriction"] = settings.floorFriction;
    s["fixedTimestep"] = settings.fixedTimestep;
    s["solverIterations"] = settings.solverIterations;
    s["ambient"] = strata::ToJson(settings.ambient);
    s["skyTop"] = strata::ToJson(settings.skyTop);
    s["skyHorizon"] = strata::ToJson(settings.skyHorizon);
    s["skyGround"] = strata::ToJson(settings.skyGround);
    s["fogDensity"] = settings.fogDensity;
    s["fogColor"] = strata::ToJson(settings.fogColor);
    s["environmentIntensity"] = settings.environmentIntensity;
    s["chapterNumber"] = settings.chapterNumber;
    s["chapterTitle"] = settings.chapterTitle;
    s["chapterStart"] = strata::ToJson(Vec3(settings.chapterStartX, settings.chapterStartY, settings.chapterStartZ));
    s["nextScene"] = settings.nextScene;
    s["nextChapter"] = settings.nextChapter;
    j["settings"] = s;
    Json arr = Json::array();
    // Parents before children so loaders can rely on order if they wish.
    std::function<void(const GameObject*)> emit = [&](const GameObject* o) {
        arr.push_back(SerializeObject(o));
        for (auto* c : o->transform.children) emit(c);
    };
    for (auto* r : Roots()) emit(r);
    j["objects"] = std::move(arr);
    return j;
}

bool Scene::FromJson(const Json& j, std::string* error) {
    auto fail = [&](const std::string& m) { if (error) *error = m; return false; };
    if (!j.is_object() || GetOr<std::string>(j, "format", "") != "strscene")
        return fail("not a .strscene document");
    if (GetOr(j, "version", 0) > 1) return fail("scene version is newer than this engine supports");
    Clear();
    name = GetOr<std::string>(j, "name", "Untitled");
    settings = SceneSettings();
    if (j.contains("settings")) {
        const Json& s = j["settings"];
        settings.gravity = GetVec3(s, "gravity", settings.gravity);
        settings.floorEnabled = GetOr(s, "floorEnabled", false);
        settings.floorY = GetOr(s, "floorY", 0.0f);
        settings.floorRestitution = GetOr(s, "floorRestitution", 0.2f);
        settings.floorFriction = GetOr(s, "floorFriction", 0.6f);
        settings.fixedTimestep = GetOr(s, "fixedTimestep", 1.0f / 60.0f);
        settings.solverIterations = GetOr(s, "solverIterations", 4);
        settings.ambient = GetVec3(s, "ambient", settings.ambient);
        settings.skyTop = GetVec3(s, "skyTop", settings.skyTop);
        settings.skyHorizon = GetVec3(s, "skyHorizon", settings.skyHorizon);
        settings.skyGround = GetVec3(s, "skyGround", settings.skyGround);
        settings.fogDensity = GetOr(s, "fogDensity", settings.fogDensity);
        settings.fogColor = GetVec3(s, "fogColor", settings.fogColor);
        settings.environmentIntensity = GetOr(s, "environmentIntensity", settings.environmentIntensity);
        settings.chapterNumber = GetOr(s, "chapterNumber", 0);
        settings.chapterTitle = GetOr<std::string>(s, "chapterTitle", "");
        Vec3 cs = GetVec3(s, "chapterStart", Vec3());
        settings.chapterStartX = cs.x; settings.chapterStartY = cs.y; settings.chapterStartZ = cs.z;
        settings.nextScene = GetOr<std::string>(s, "nextScene", "");
        settings.nextChapter = GetOr(s, "nextChapter", 0);
    }
    if (!j.contains("objects") || !j["objects"].is_array()) return true;
    const Json& arr = j["objects"];
    for (const Json& oj : arr) {
        UUID id = UUID::FromString(GetOr<std::string>(oj, "id", ""));
        if (!id || m_byId.count(id.Value())) id = UUID::Generate();
        GameObject* o = AddRaw(id, GetOr<std::string>(oj, "name", "Object"));
        o->active = GetOr(oj, "active", true);
        o->visible = GetOr(oj, "visible", true);
        o->isFolder = GetOr(oj, "isFolder", false);
        o->layer = Clamp(GetOr(oj, "layer", 0), 0, 31);
        if (oj.contains("visgroups") && oj["visgroups"].is_array())
            for (const auto& vg : oj["visgroups"])
                if (vg.is_string()) o->visgroups.push_back(vg.get<std::string>());
        o->transform.position = GetVec3(oj, "position");
        o->transform.euler = GetVec3(oj, "rotation");
        o->transform.scale = GetVec3(oj, "scale", Vec3(1, 1, 1));
        if (oj.contains("components") && oj["components"].is_array()) {
            for (const Json& cj : oj["components"]) {
                ComponentType t;
                if (!ComponentTypeFromName(GetOr<std::string>(cj, "type", ""), t)) {
                    STRATA_WARN("Scene load: unknown component type '{}' on '{}'",
                                GetOr<std::string>(cj, "type", "?"), o->name);
                    continue;
                }
                Component* c = o->Add(t);
                c->FromJson(cj);
                c->enabled = GetOr(cj, "enabled", true);
            }
        }
    }
    // Second pass: parents (ids as written in the file).
    size_t i = 0;
    for (const Json& oj : arr) {
        GameObject* o = m_objects[i++].get();
        std::string pid = GetOr<std::string>(oj, "parent", "");
        if (pid.empty()) continue;
        GameObject* p = FindById(UUID::FromString(pid));
        if (p && p != o && !p->IsDescendantOf(o)) {
            o->transform.parent = p;
            p->transform.children.push_back(o);
        }
    }
    return true;
}

bool Scene::Save(const std::string& path, std::string* error) {
    if (!fs::WriteText(path, ToJson().dump(2))) {
        if (error) *error = "cannot write " + path;
        return false;
    }
    filePath = path;
    return true;
}

bool Scene::Load(const std::string& path, std::string* error) {
    if (!fs::Exists(path)) { if (error) *error = "file not found: " + path; return false; }
    Json j = Json::parse(fs::ReadText(path), nullptr, false);
    if (j.is_discarded()) { if (error) *error = "invalid JSON in " + path; return false; }
    if (!FromJson(j, error)) return false;
    filePath = path;
    return true;
}

bool Scene::Restore(const std::string& snapshot) {
    Json j = Json::parse(snapshot, nullptr, false);
    if (j.is_discarded()) return false;
    std::string path = filePath;
    bool ok = FromJson(j);
    filePath = path;
    return ok;
}

void Scene::SerializeSubtree(const GameObject* o, Json& arr) const {
    arr.push_back(SerializeObject(o));
    for (auto* c : o->transform.children) SerializeSubtree(c, arr);
}

GameObject* Scene::InstantiateObjects(const Json& arr, GameObject* rootParent) {
    if (!arr.is_array() || arr.empty()) return nullptr;
    std::unordered_map<std::string, UUID> remap;
    GameObject* first = nullptr;
    std::vector<GameObject*> created;
    for (const Json& oj : arr) {
        UUID id = UUID::Generate();
        remap[GetOr<std::string>(oj, "id", "")] = id;
        GameObject* o = AddRaw(id, GetOr<std::string>(oj, "name", "Object"));
        if (!first) first = o;
        o->active = GetOr(oj, "active", true);
        o->visible = GetOr(oj, "visible", true);
        o->isFolder = GetOr(oj, "isFolder", false);
        o->layer = Clamp(GetOr(oj, "layer", 0), 0, 31);
        if (oj.contains("visgroups") && oj["visgroups"].is_array())
            for (const auto& vg : oj["visgroups"])
                if (vg.is_string()) o->visgroups.push_back(vg.get<std::string>());
        o->transform.position = GetVec3(oj, "position");
        o->transform.euler = GetVec3(oj, "rotation");
        o->transform.scale = GetVec3(oj, "scale", Vec3(1, 1, 1));
        if (oj.contains("components") && oj["components"].is_array()) {
            for (const Json& cj : oj["components"]) {
                ComponentType t;
                if (!ComponentTypeFromName(GetOr<std::string>(cj, "type", ""), t)) continue;
                Component* c = o->Add(t);
                c->FromJson(cj);
                c->enabled = GetOr(cj, "enabled", true);
            }
        }
        created.push_back(o);
    }
    for (size_t i = 0; i < created.size(); ++i) {
        GameObject* parent = nullptr;
        if (i == 0) parent = rootParent;
        else {
            auto it = remap.find(GetOr<std::string>(arr[i], "parent", ""));
            if (it != remap.end()) parent = FindById(it->second);
        }
        if (parent) {
            created[i]->transform.parent = parent;
            parent->transform.children.push_back(created[i]);
        }
    }
    return first;
}

GameObject* Scene::Duplicate(GameObject* src) {
    if (!src) return nullptr;
    Json arr = Json::array();
    SerializeSubtree(src, arr);
    GameObject* first = InstantiateObjects(arr, src->transform.parent);
    if (first) first->name = UniqueName(src->name);
    return first;
}

Json Scene::SubtreeToJson(const GameObject* o) const {
    Json arr = Json::array();
    if (!o) return arr;
    SerializeSubtree(o, arr);
    // The root is stored detached; keep where it sits in the world.
    arr[0]["parent"] = "";
    arr[0]["position"] = strata::ToJson(o->transform.WorldPosition());
    return arr;
}

} // namespace strata
