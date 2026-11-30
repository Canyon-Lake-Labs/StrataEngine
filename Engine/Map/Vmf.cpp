// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Map/Vmf.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Scene/Scene.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <utility>
#include <vector>

namespace strata {
namespace {

struct Token {
    std::string text;
    bool quoted = false;
};

bool Tokenize(const std::string& text, std::vector<Token>& out, std::string* error) {
    size_t i = 0;
    while (i < text.size()) {
        unsigned char c = (unsigned char)text[i];
        if (std::isspace(c)) { ++i; continue; }
        if (text.compare(i, 2, "//") == 0) {
            while (i < text.size() && text[i] != '\n') ++i;
            continue;
        }
        if (text[i] == '{' || text[i] == '}') {
            out.push_back({std::string(1, text[i]), false});
            ++i;
            continue;
        }
        if (text[i] == '"') {
            ++i;
            std::string s;
            bool closed = false;
            while (i < text.size()) {
                if (text[i] == '"') { closed = true; ++i; break; }
                if (text[i] == '\\' && i + 1 < text.size()) {
                    char e = text[i + 1];
                    if (e == '"' || e == '\\') { s += e; i += 2; continue; }
                }
                s += text[i++];
            }
            if (!closed) {
                if (error) *error = "unterminated quoted VMF value";
                return false;
            }
            out.push_back({std::move(s), true});
            continue;
        }
        size_t start = i;
        while (i < text.size() && !std::isspace((unsigned char)text[i]) &&
               text[i] != '{' && text[i] != '}' && text.compare(i, 2, "//") != 0)
            ++i;
        if (i > start) out.push_back({text.substr(start, i - start), false});
    }
    return true;
}

struct Node {
    std::string name;
    std::vector<std::pair<std::string, std::string>> values;
    std::vector<Node> children;

    const std::string* Get(const std::string& key) const {
        for (const auto& kv : values)
            if (kv.first == key) return &kv.second;
        return nullptr;
    }
    std::string GetOr(const std::string& key, const std::string& fallback = "") const {
        const std::string* v = Get(key);
        return v ? *v : fallback;
    }
    const Node* Child(const std::string& n) const {
        for (const auto& c : children) if (c.name == n) return &c;
        return nullptr;
    }
};

bool ParseBlock(const std::vector<Token>& tokens, size_t& at, Node& node) {
    if (at >= tokens.size() || tokens[at].text != "{") return false;
    ++at;
    while (at < tokens.size()) {
        if (tokens[at].text == "}") { ++at; return true; }
        if (tokens[at].text == "{") return false;
        std::string key = tokens[at++].text;
        if (at >= tokens.size()) return false;
        if (tokens[at].text == "{") {
            Node child;
            child.name = key;
            if (!ParseBlock(tokens, at, child)) return false;
            node.children.push_back(std::move(child));
        } else {
            node.values.emplace_back(key, tokens[at++].text);
        }
    }
    return false;
}

std::vector<float> Numbers(const std::string& text) {
    std::vector<float> out;
    std::string clean;
    clean.reserve(text.size());
    for (char c : text) {
        if (c == '(' || c == ')' || c == ',' || c == '"') clean += ' ';
        else clean += c;
    }
    std::stringstream ss(clean);
    float v;
    while (ss >> v) out.push_back(v);
    return out;
}

Vec3 Vec3FromText(const std::string& text, Vec3 fallback = {}) {
    auto n = Numbers(text);
    return n.size() >= 3 ? Vec3(n[0], n[1], n[2]) : fallback;
}

Vec3 AnglesFromText(const std::string& text) {
    auto n = Numbers(text);
    return n.size() >= 3 ? Vec3(n[0], n[1], n[2]) : Vec3();
}

AABB SolidBounds(const Node& solid) {
    AABB b;
    for (const auto& side : solid.children) {
        if (side.name != "side") continue;
        const std::string* plane = side.Get("plane");
        if (!plane) continue;
        auto n = Numbers(*plane);
        for (size_t i = 0; i + 2 < n.size(); i += 3)
            b.Expand(Vec3(n[i], n[i + 1], n[i + 2]));
    }
    return b;
}

Vec3 ColorFromLight(const std::string& text, Vec3 fallback) {
    auto n = Numbers(text);
    if (n.size() < 3) return fallback;
    return Vec3(Clamp(n[0] / 255.0f, 0.0f, 4.0f),
                Clamp(n[1] / 255.0f, 0.0f, 4.0f),
                Clamp(n[2] / 255.0f, 0.0f, 4.0f));
}

float LightIntensity(const std::string& text) {
    auto n = Numbers(text);
    if (n.size() < 4) return 1.0f;
    return Clamp(n[3] / 200.0f, 0.0f, 20.0f);
}


GameObject* AddBrush(Scene& scene, const Node& solid, const std::string& baseName, GameObject* parent, bool trigger = false) {
    AABB b = SolidBounds(solid);
    if (!b.Valid()) return nullptr;
    Vec3 size = b.Size();
    if (size.x <= 0.001f || size.y <= 0.001f || size.z <= 0.001f) return nullptr;
    GameObject* o = scene.CreatePrimitive("cube", scene.UniqueName(baseName), parent);
    o->transform.position = b.Center();
    o->transform.scale = size;
    if (auto* collider = o->Get<BoxCollider>()) {
        collider->size = Vec3(1, 1, 1);
        collider->isTrigger = trigger;
    }
    if (!trigger) {
        if (auto* rb = o->Add<Rigidbody>()) rb->isStatic = true;
    }
    if (auto* mr = o->Get<MeshRenderer>()) {
        mr->material.albedo = {0.48f, 0.50f, 0.54f};
        mr->material.roughness = 0.82f;
        for (const auto& side : solid.children) {
            if (side.name != "side") continue;
            if (const std::string* mat = side.Get("material")) {
                if (mat->find("toolstrigger") != std::string::npos) mr->material.albedo = {0.2f, 0.7f, 0.35f};
                else if (mat->find("toolsinvisible") != std::string::npos) mr->material.albedo = {0.15f, 0.15f, 0.18f};
                break;
            }
        }
    }
    o->visgroups.push_back("VMF Brushes");
    return o;
}

void ImportEntity(Scene& scene, const Node& entity) {
    std::string cls = entity.GetOr("classname", "entity");
    std::string targetName = entity.GetOr("targetname", "");
    Vec3 origin = Vec3FromText(entity.GetOr("origin", "0 0 0"));
    Vec3 angles = AnglesFromText(entity.GetOr("angles", "0 0 0"));
    bool isTriggerClass = cls.rfind("trigger_", 0) == 0;
    std::vector<EntityOutput> outputs;
    for (const auto& child : entity.children) {
        if (child.name != "output") continue;
        EntityOutput out;
        out.event = child.GetOr("outputname", "OnTrigger");
        out.target = child.GetOr("targetname", "");
        out.input = child.GetOr("inputname", "Enable");
        out.parameter = child.GetOr("overrideparam", "");
        out.delay = 0.0f;
        if (const std::string* delay = child.Get("delay")) {
            auto n = Numbers(*delay);
            if (!n.empty()) out.delay = std::max(0.0f, n[0]);
        }
        out.once = child.GetOr("times", "-1") == "1";
        outputs.push_back(out);
    }
    auto attachIO = [&](GameObject* o, bool trigger) {
        if (!o || (outputs.empty() && !isTriggerClass)) return;
        auto* io = o->Add<EntityIOComponent>();
        io->targetName = targetName.empty() ? cls : targetName;
        io->trigger = trigger || isTriggerClass;
        io->fireOnce = cls == "trigger_once";
        io->outputs = outputs;
    };

    if (cls == "light" || cls == "light_spot" || cls == "light_environment") {
        GameObject* o = scene.CreateObject(scene.UniqueName(cls == "light_spot" ? "Spot Light" : cls == "light_environment" ? "Sun" : "Point Light"));
        auto* l = o->Add<LightComponent>();
        l->lightType = cls == "light_spot" ? LightType::Spot : cls == "light_environment" ? LightType::Directional : LightType::Point;
        l->color = ColorFromLight(entity.GetOr("_light", "255 255 255 200"), Vec3(1, 1, 1));
        l->intensity = LightIntensity(entity.GetOr("_light", "255 255 255 200"));
        l->range = 12.0f;
        if (const std::string* dist = entity.Get("_distance")) {
            auto n = Numbers(*dist);
            if (!n.empty()) l->range = Clamp(n[0] * 0.02f, 1.0f, 500.0f);
        }
        o->transform.position = origin;
        o->transform.euler = angles;
        o->visgroups.push_back("VMF Lights");
        attachIO(o, false);
        return;
    }

    if (cls == "info_player_start" || cls == "info_player_terrorist" || cls == "info_player_counterterrorist") {
        GameObject* o = scene.CreateObject(scene.UniqueName("Player Start"));
        o->transform.position = origin;
        o->transform.euler = {0, angles.y, 0};
        o->visgroups.push_back("VMF Spawns");
        attachIO(o, false);
        return;
    }

    if (cls == "prop_static" || cls == "prop_physics" || cls == "prop_dynamic" || cls == "prop_ragdoll") {
        GameObject* o = scene.CreatePrimitive("cube", scene.UniqueName("Prop"), nullptr);
        o->transform.position = origin;
        o->transform.euler = angles;
        if (const std::string* scale = entity.Get("scale")) {
            auto n = Numbers(*scale);
            if (!n.empty()) o->transform.scale = Vec3(std::max(0.05f, n[0]));
        }
        if (auto* mr = o->Get<MeshRenderer>()) {
            mr->material.albedo = {0.55f, 0.36f, 0.18f};
            mr->material.roughness = 0.55f;
        }
        if (cls == "prop_physics") {
            if (auto* rb = o->Add<Rigidbody>()) rb->mass = 2.0f;
        } else {
            if (auto* rb = o->Add<Rigidbody>()) rb->isStatic = true;
        }
        o->visgroups.push_back("VMF Props");
        attachIO(o, false);
        return;
    }

    // Point entities (logic_relay, info_target, env_*): preserve their origin and
    // a visible name so a future I/O graph can target them.
    GameObject* o = scene.CreateObject(scene.UniqueName(cls), nullptr);
    o->transform.position = origin;
    o->transform.euler = angles;
    o->visgroups.push_back("VMF Entities");
    attachIO(o, false);

    for (const auto& child : entity.children) {
        if (child.name == "solid") {
            GameObject* brush = AddBrush(scene, child, cls + " Brush", o, isTriggerClass);
            if (brush && (isTriggerClass || !outputs.empty())) {
                attachIO(brush, isTriggerClass);
                brush->visgroups.push_back("VMF Triggers");
            }
        }
    }
}

} // namespace

bool ImportVmfText(const std::string& text, Scene& scene, std::string* error) {
    if (error) error->clear();
    std::vector<Token> tokens;
    if (!Tokenize(text, tokens, error)) return false;
    size_t at = 0;
    Node root;
    while (at < tokens.size()) {
        if (tokens[at].text == "{") {
            if (error) *error = "unexpected VMF block";
            return false;
        }
        Node child;
        child.name = tokens[at++].text;
        if (at >= tokens.size() || tokens[at].text != "{") continue;
        if (!ParseBlock(tokens, at, child)) {
            if (error) *error = "malformed VMF block '" + child.name + "'";
            return false;
        }
        root.children.push_back(std::move(child));
    }

    int brushes = 0, entities = 0;
    for (const Node& top : root.children) {
        if (top.name == "world") {
            for (const Node& child : top.children) {
                if (child.name == "solid") { AddBrush(scene, child, "Brush", nullptr); ++brushes; }
            }
        } else if (top.name == "entity") {
            ImportEntity(scene, top);
            ++entities;
        }
    }
    STRATA_INFO("VMF imported: {} world brushes, {} entities", brushes, entities);
    return true;
}

bool ImportVmfFile(const std::string& path, Scene& scene, std::string* error) {
    if (!fs::IsFile(path)) {
        if (error) *error = "VMF file not found: " + path;
        return false;
    }
    return ImportVmfText(fs::ReadText(path), scene, error);
}

} // namespace strata
