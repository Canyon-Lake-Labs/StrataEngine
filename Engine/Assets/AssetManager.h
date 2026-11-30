// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Assets/AudioClip.h"
#include "Assets/Project.h"
#include "Renderer/Mesh.h"
#include "Renderer/Texture.h"
#include <memory>
#include <string>
#include <unordered_map>

namespace strata {

// Resolves project-relative asset references and caches the decoded result.
// Mesh references: "builtin:cube|sphere|cylinder|plane" or a path to an .obj.
// A missing or broken asset never aborts: the failure is logged once and a
// visible fallback (cube / checker texture) or nullptr (audio) is returned.
class AssetManager {
public:
    static AssetManager& Get();

    void SetProject(const Project& p);
    void SetRoot(const fs::Path& root) { m_root = root; Clear(); }
    const fs::Path& Root() const { return m_root; }

    // When false, meshes/textures stay CPU-only (headless tests, tools).
    void SetGpuEnabled(bool on) { m_gpu = on; }

    fs::Path Resolve(const std::string& ref) const;
    std::string MakeRelative(const fs::Path& absolute) const;

    Mesh* GetMesh(const std::string& ref);
    Texture* GetTexture(const std::string& ref);          // checker fallback on failure
    Texture* DefaultTexture();
    const AudioClip* GetAudio(const std::string& ref);    // nullptr on failure

    // Copies a file into <project>/Assets/<subdir>. Returns the relative reference or "".
    std::string Import(const fs::Path& source, const std::string& subdir = "");

    void Clear();   // drops everything (call with GL context current when GPU is enabled)
    int FailedCount() const { return (int)m_failed.size(); }

private:
    fs::Path m_root;
    bool m_gpu = false;
    std::unordered_map<std::string, std::unique_ptr<Mesh>> m_meshes;
    std::unordered_map<std::string, std::unique_ptr<Texture>> m_textures;
    std::unordered_map<std::string, std::unique_ptr<AudioClip>> m_audio;
    std::unordered_map<std::string, bool> m_failed;
    std::unique_ptr<Texture> m_default;
};

} // namespace strata
