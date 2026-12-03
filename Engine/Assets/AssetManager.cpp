// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/DebugTools.h"
#include <chrono>
#include "Assets/AssetManager.h"
#include "Assets/ObjLoader.h"
#include "Assets/GltfLoader.h"
#include "Core/Log.h"

namespace strata {

AssetManager& AssetManager::Get() {
    static AssetManager inst;
    return inst;
}

void AssetManager::SetProject(const Project& p) {
    m_root = p.root;
    Clear();
}

fs::Path AssetManager::Resolve(const std::string& ref) const {
    fs::Path p(ref);
    if (p.is_absolute() || m_root.empty()) return p;
    return m_root / p;
}

std::string AssetManager::MakeRelative(const fs::Path& absolute) const {
    if (m_root.empty()) return absolute.generic_string();
    return fs::NormalizeSlashes(fs::Relative(absolute, m_root));
}

Mesh* AssetManager::GetMesh(const std::string& ref) {
    auto it = m_meshes.find(ref);
    if (it != m_meshes.end()) return it->second.get();

    std::unique_ptr<Mesh> mesh;
    if (ref.rfind("builtin:", 0) == 0) {
        std::string kind = ref.substr(8);
        if (kind == "cube") mesh.reset(Mesh::CreateCube());
        else if (kind == "sphere") mesh.reset(Mesh::CreateSphere());
        else if (kind == "cylinder") mesh.reset(Mesh::CreateCylinder());
        else if (kind == "plane") mesh.reset(Mesh::CreatePlane());
        else if (kind == "viewmodel_rifle") mesh.reset(Mesh::CreateViewmodelRifle());
        else if (kind == "viewmodel_physgun") mesh.reset(Mesh::CreateViewmodelPhysgun());
        else if (kind == "viewmodel_shotgun") mesh.reset(Mesh::CreateViewmodelShotgun());
        else if (!m_failed[ref]) { m_failed[ref] = true; STRATA_WARN("unknown builtin mesh '{}'", ref); }
    } else if (!ref.empty()) {
        std::vector<Vertex> v;
        std::vector<uint32_t> i;
        std::string err;
        std::string ext = fs::Extension(ref);
        bool isGltf = ext == "gltf" || ext == "glb";
        if (isGltf ? LoadGltfFile(Resolve(ref).string(), v, i, &err) : LoadObjFile(Resolve(ref).string(), v, i, &err)) {
            mesh = std::make_unique<Mesh>();
            mesh->name = ref;
            mesh->SetData(std::move(v), std::move(i));
        } else if (!m_failed[ref]) {
            m_failed[ref] = true;
            STRATA_ERROR("mesh '{}': {}", ref, err);
        }
    }
    if (!mesh) {   // visible fallback, remembered under this reference
        mesh.reset(Mesh::CreateCube());
    }
    if (m_gpu) mesh->Upload();
    Mesh* raw = mesh.get();
    m_meshes[ref] = std::move(mesh);
    return raw;
}

Texture* AssetManager::DefaultTexture() {
    if (!m_default) {
        m_default = std::make_unique<Texture>();
        if (m_gpu) m_default->CreateChecker();
    }
    return m_default.get();
}

Texture* AssetManager::GetTexture(const std::string& ref) {
    if (ref.empty()) return nullptr;
    auto it = m_textures.find(ref);
    if (it != m_textures.end()) return it->second.get();
    auto tex = std::make_unique<Texture>();
    if (m_gpu) {
        TimerScope loadTimer("asset:load");
        auto t0 = std::chrono::steady_clock::now();
        struct Done { std::chrono::steady_clock::time_point t0; ~Done() { auto& c = Perf(); ++c.assetLoads; c.assetLoadMsTotal += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); } } done{t0};
        if (!tex->LoadFromFile(Resolve(ref).string())) {
            if (!m_failed[ref]) { m_failed[ref] = true; STRATA_ERROR("texture '{}' failed to load; using checker", ref); }
            tex->CreateChecker();
        }
    }
    Texture* raw = tex.get();
    m_textures[ref] = std::move(tex);
    return raw;
}

const AudioClip* AssetManager::GetAudio(const std::string& ref) {
    if (ref.empty()) return nullptr;
    auto it = m_audio.find(ref);
    if (it != m_audio.end()) return it->second.get();
    auto clip = std::make_unique<AudioClip>();
    std::string err;
    if (!DecodeAudioFile(Resolve(ref).string(), *clip, &err)) {
        if (!m_failed[ref]) { m_failed[ref] = true; STRATA_ERROR("audio '{}': {}", ref, err); }
        m_audio[ref] = nullptr;
        return nullptr;
    }
    const AudioClip* raw = clip.get();
    m_audio[ref] = std::move(clip);
    return raw;
}

std::string AssetManager::Import(const fs::Path& source, const std::string& subdir) {
    if (m_root.empty() || !fs::Exists(source)) return "";
    std::string sub = subdir;
    if (sub.empty()) {
        switch (ClassifyAsset(source)) {
        case AssetKind::Mesh: sub = "Models"; break;
        case AssetKind::Texture: sub = "Textures"; break;
        case AssetKind::Audio: sub = "Audio"; break;
        case AssetKind::Script: sub = "Scripts"; break;
        case AssetKind::Scene: sub = "Scenes"; break;
        case AssetKind::Prefab: sub = "Prefabs"; break;
        default: sub = ""; break;
        }
    }
    fs::Path dir = m_root / "Assets" / sub;
    fs::CreateDirectories(dir);
    fs::Path dest = dir / source.filename();
    if (!fs::Copy(source, dest)) return "";
    return MakeRelative(dest);
}

void AssetManager::Clear() {
    m_meshes.clear();
    m_textures.clear();
    m_audio.clear();
    m_failed.clear();
    m_default.reset();
}

} // namespace strata
