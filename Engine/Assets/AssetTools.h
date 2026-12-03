// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Asset manager logic (no ImGui/GL): scanning, search, filters, metadata sidecars, import
// settings, dependencies, validation, duplicate and missing-asset detection, model inspection.
#pragma once

#include "Core/FileSystem.h"
#include "Core/Json.h"
#include <cstdint>
#include <string>
#include <vector>

namespace strata {

enum class AssetType { Other, Folder, Scene, Prefab, Weapon, UI, Model, Texture, Audio, Font, Script, Material, Shader, Data };
const char* AssetTypeName(AssetType t);
AssetType ClassifyAssetType(const std::string& pathOrName);   // by extension, extended set
bool IsModelExt(const std::string& ext);                      // obj, gltf, glb
bool IsTextureExt(const std::string& ext);                    // png jpg jpeg tga bmp
bool IsAudioExt(const std::string& ext);                      // wav mp3 ogg
bool IsFontExt(const std::string& ext);                       // ttf otf

// Per-asset settings stored beside the file as "<file>.meta" (JSON).
struct ImportSettings {
    // models
    float scale = 1.0f;
    bool flipUV = false, generateNormals = false, mergeMeshes = true;
    // textures
    bool generateMips = true, srgb = true, pixelArt = false;   // pixelArt = nearest filtering
    int maxSize = 0;                                           // 0 = unlimited
    // audio
    bool streaming = false, forceMono = false;
    // fonts
    int fontSize = 16;
    Json ToJson() const;
    static ImportSettings FromJson(const Json& j);
};

struct AssetMeta {
    bool favorite = false;
    std::vector<std::string> tags;
    std::string notes;
    ImportSettings import;
    uint64_t importedHash = 0;       // content hash at last (re)import; 0 = never imported
    Json ToJson() const;
    static AssetMeta FromJson(const Json& j);
};
fs::Path MetaPathFor(const fs::Path& asset);
AssetMeta LoadMeta(const fs::Path& asset);
bool SaveMeta(const fs::Path& asset, const AssetMeta& m);

uint64_t HashFile(const fs::Path& p);          // FNV-1a over contents; 0 when unreadable

struct AssetEntry {
    std::string ref;                 // project-relative, forward slashes ("Assets/Models/a.obj")
    std::string name;
    AssetType type = AssetType::Other;
    uint64_t size = 0;
    int64_t modified = 0;
    bool favorite = false;
    std::vector<std::string> tags;
};

struct AssetQuery {
    std::string text;                // case-insensitive substring of name, ref or tag
    std::vector<AssetType> types;    // empty = all
    bool favoritesOnly = false;
    std::string folder;              // empty = everywhere, else ref prefix
    bool recursive = true;
};

enum class DepKind { Asset, Script };
struct AssetIssue { std::string ref; bool error = false; std::string message; };

class AssetDatabase {
public:
    // Scans <projectRoot>/Assets recursively (".meta" sidecars are not entries).
    void Scan(const fs::Path& projectRoot);
    const std::vector<AssetEntry>& Entries() const { return m_entries; }
    const fs::Path& Root() const { return m_root; }

    std::vector<AssetEntry> Search(const AssetQuery& q) const;
    std::vector<std::string> Folders() const;               // every folder ref under Assets, sorted
    const AssetEntry* Find(const std::string& ref) const;

    // Direct references found inside a text asset (scene/prefab/weapon/ui/script/material):
    // any quoted string naming a path under Assets/.
    std::vector<std::string> DependenciesOf(const std::string& ref) const;
    // Assets whose contents reference `ref`.
    std::vector<std::string> DependentsOf(const std::string& ref) const;
    // References that point at files which do not exist, grouped by the asset that holds them.
    std::vector<AssetIssue> FindMissing() const;
    // Groups of assets with identical contents (same size and hash).
    std::vector<std::vector<std::string>> FindDuplicates() const;
    // Empty/oversized/unreadable/undecodable files, bad JSON in .str*/.strataui, mesh problems.
    std::vector<AssetIssue> Validate() const;
    // Assets not referenced by anything else (scenes/scripts/ui count as roots).
    std::vector<std::string> FindUnused() const;
    // Assets whose content changed since the recorded import hash.
    std::vector<std::string> NeedsReimport() const;
    // Marks the asset imported at its current content (optionally with new settings).
    bool MarkImported(const std::string& ref, const ImportSettings* settings = nullptr);

private:
    fs::Path m_root;
    std::vector<AssetEntry> m_entries;
    bool IsTextAsset(AssetType t) const;
};

// Recently opened assets (most recent first, unique, capped) and favorites persisted per project.
class AssetHistory {
public:
    void Push(const std::string& ref);
    const std::vector<std::string>& Recent() const { return m_recent; }
    void Load(const fs::Path& projectRoot);
    void Save(const fs::Path& projectRoot) const;
    void Clear() { m_recent.clear(); }
private:
    std::vector<std::string> m_recent;
};

// Batch import: copies each source into Assets/<subdir-by-type> (Models, Textures, Audio, Fonts, ...),
// never overwriting (name collisions get _1, _2...). Writes default meta files.
struct ImportResult { std::string source, ref, error; bool ok = false; };
std::vector<ImportResult> BatchImport(const fs::Path& projectRoot, const std::vector<std::string>& sources,
                                      const std::string& forcedSubdir = "");
// Imports every supported file under `folder` (non-recursive=false walks subfolders).
std::vector<std::string> CollectImportable(const fs::Path& folder, bool recursive = true);

// ---- Model inspection (meshes, materials, textures, skeletons, animations).
struct ModelInfo {
    bool ok = false;
    std::string error, format;
    int meshes = 0, primitives = 0, vertices = 0, triangles = 0;
    int materials = 0, textures = 0, skins = 0, joints = 0, animations = 0;
    std::vector<std::string> materialNames, textureRefs, animationNames;
    std::vector<float> animationDurations;
    Vec3 boundsMin, boundsMax;
};
ModelInfo InspectModelText(const std::string& ext, const std::string& text, const std::vector<uint8_t>* glbBin = nullptr);
ModelInfo InspectModelFile(const fs::Path& file);

} // namespace strata
