// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Scene/SceneInspect.h"
#include "Core/DebugTools.h"
#include "Scene/Scene.h"
#include "Scene/GameObject.h"

namespace strata {

std::vector<std::string> ComponentNames(const Scene& scene, const GameObject& obj) {
    std::vector<std::string> names;
    Json arr = scene.SubtreeToJson(&obj);
    if (!arr.is_array() || arr.empty() || !arr[0].is_object()) return names;
    const Json& o = arr[0];
    auto it = o.find("components");
    if (it == o.end()) return names;
    if (it->is_object()) for (auto& [k, v] : it->items()) names.push_back(k);
    else if (it->is_array()) for (auto& c : *it) if (c.is_object() && c.contains("type")) names.push_back(c["type"].get<std::string>());
    return names;
}

static Json NodeJson(const Scene& scene, const GameObject& o) {
    Json n = {{"id", o.id.ToString()}, {"name", o.name}, {"active", o.active}};
    n["components"] = ComponentNames(scene, o);
    Json kids = Json::array();
    for (auto* c : o.transform.children) kids.push_back(NodeJson(scene, *c));
    n["children"] = kids;
    return n;
}

Json SceneTreeJson(const Scene& scene) {
    Json roots = Json::array();
    for (auto* r : scene.Roots()) roots.push_back(NodeJson(scene, *r));
    return {{"scene", scene.name}, {"objects", (int)scene.ObjectCount()}, {"roots", roots}};
}

Json ObjectJson(const Scene& scene, const std::string& id) {
    GameObject* o = scene.FindById(UUID::FromString(id));
    if (!o) return nullptr;
    Json arr = scene.SubtreeToJson(o);
    Json r = {{"id", o->id.ToString()}, {"name", o->name}, {"active", o->active},
              {"activeInHierarchy", o->ActiveInHierarchy()}};
    r["worldPosition"] = ToJson(o->transform.WorldPosition());
    if (o->transform.parent) r["parent"] = o->transform.parent->id.ToString();
    r["children"] = (int)o->transform.children.size();
    if (arr.is_array() && !arr.empty()) r["data"] = arr[0];
    return r;
}

Json StatsJson() {
    const PerfCounters& c = Perf();
    Json j = {{"drawCalls", c.drawCalls}, {"triangles", c.triangles}, {"textureBytes", c.textureBytes},
              {"textureCount", c.textureCount}, {"assetLoads", c.assetLoads}, {"assetLoadMsTotal", c.assetLoadMsTotal},
              {"gpuMs", c.gpuMs}, {"processBytes", ProcessMemoryBytes()}};
    Json timers = Json::object();
    for (const auto& [name, s] : Timers().All())
        timers[name] = {{"last", s.Last()}, {"avg", s.Average()}, {"max", s.Max()}, {"p95", s.Percentile(0.95f)}};
    j["timers"] = timers;
    return j;
}

std::string DebugRoute(const std::string& path, const Scene* scene) {
    if (path == "/" || path == "/index") return Json{{"routes", Json::array({"/stats", "/scene", "/object/<id>", "/errors"})}}.dump();
    if (path == "/stats") return StatsJson().dump();
    if (path == "/errors") return Exceptions().ToJson().dump();
    if (!scene) return Json{{"error", "no scene loaded"}}.dump();
    if (path == "/scene") return SceneTreeJson(*scene).dump();
    if (path.compare(0, 8, "/object/") == 0) {
        Json o = ObjectJson(*scene, path.substr(8));
        return o.is_null() ? Json{{"error", "unknown object"}}.dump() : o.dump();
    }
    return "";
}

} // namespace strata
