// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Assets/AssetTools.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <set>

namespace strata {

namespace {
std::string Low(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
std::string ExtOf(const std::string& n) {
    size_t d = n.find_last_of('.');
    return d == std::string::npos ? std::string() : Low(n.substr(d + 1));
}
const uint64_t kMaxReasonable = 512ull * 1024 * 1024;
} // namespace

const char* AssetTypeName(AssetType t) {
    switch (t) {
    case AssetType::Folder: return "Folder";   case AssetType::Scene: return "Scene";
    case AssetType::Prefab: return "Prefab";   case AssetType::Weapon: return "Weapon";
    case AssetType::UI: return "UI";           case AssetType::Model: return "Model";
    case AssetType::Texture: return "Texture"; case AssetType::Audio: return "Audio";
    case AssetType::Font: return "Font";       case AssetType::Script: return "Script";
    case AssetType::Material: return "Material"; case AssetType::Shader: return "Shader";
    case AssetType::Data: return "Data";       default: return "Other";
    }
}

bool IsModelExt(const std::string& e) { return e == "obj" || e == "gltf" || e == "glb"; }
bool IsTextureExt(const std::string& e) { return e == "png" || e == "jpg" || e == "jpeg" || e == "tga" || e == "bmp"; }
bool IsAudioExt(const std::string& e) { return e == "wav" || e == "mp3" || e == "ogg"; }
bool IsFontExt(const std::string& e) { return e == "ttf" || e == "otf"; }

AssetType ClassifyAssetType(const std::string& name) {
    std::string e = ExtOf(name);
    if (e == "strscene") return AssetType::Scene;
    if (e == "strprefab") return AssetType::Prefab;
    if (e == "strweapon") return AssetType::Weapon;
    if (e == "strataui") return AssetType::UI;
    if (e == "strmat") return AssetType::Material;
    if (IsModelExt(e)) return AssetType::Model;
    if (IsTextureExt(e)) return AssetType::Texture;
    if (IsAudioExt(e)) return AssetType::Audio;
    if (IsFontExt(e)) return AssetType::Font;
    if (e == "lua" || e == "gd" || e == "gds") return AssetType::Script;
    if (e == "glsl" || e == "vert" || e == "frag" || e == "shader") return AssetType::Shader;
    if (e == "json" || e == "txt" || e == "csv" || e == "mtl") return AssetType::Data;
    return AssetType::Other;
}

// ---------------------------------------------------------------- meta
Json ImportSettings::ToJson() const {
    return {{"scale", scale}, {"flipUV", flipUV}, {"generateNormals", generateNormals}, {"mergeMeshes", mergeMeshes},
            {"generateMips", generateMips}, {"srgb", srgb}, {"pixelArt", pixelArt}, {"maxSize", maxSize},
            {"streaming", streaming}, {"forceMono", forceMono}, {"fontSize", fontSize}};
}
ImportSettings ImportSettings::FromJson(const Json& j) {
    ImportSettings s;
    s.scale = GetOr(j, "scale", s.scale);   s.flipUV = GetOr(j, "flipUV", s.flipUV);
    s.generateNormals = GetOr(j, "generateNormals", s.generateNormals);
    s.mergeMeshes = GetOr(j, "mergeMeshes", s.mergeMeshes);
    s.generateMips = GetOr(j, "generateMips", s.generateMips);
    s.srgb = GetOr(j, "srgb", s.srgb);      s.pixelArt = GetOr(j, "pixelArt", s.pixelArt);
    s.maxSize = GetOr(j, "maxSize", s.maxSize);
    s.streaming = GetOr(j, "streaming", s.streaming); s.forceMono = GetOr(j, "forceMono", s.forceMono);
    s.fontSize = GetOr(j, "fontSize", s.fontSize);
    if (!(s.scale > 0.0f)) s.scale = 1.0f;
    return s;
}
Json AssetMeta::ToJson() const {
    return {{"favorite", favorite}, {"tags", tags}, {"notes", notes}, {"import", import.ToJson()},
            {"importedHash", std::to_string(importedHash)}};
}
AssetMeta AssetMeta::FromJson(const Json& j) {
    AssetMeta m;
    if (!j.is_object()) return m;
    m.favorite = GetOr(j, "favorite", false);
    m.tags = GetOr<std::vector<std::string>>(j, "tags", {});
    m.notes = GetOr<std::string>(j, "notes", "");
    if (j.contains("import")) m.import = ImportSettings::FromJson(j["import"]);
    try { m.importedHash = std::stoull(GetOr<std::string>(j, "importedHash", "0")); } catch (...) {}
    return m;
}
fs::Path MetaPathFor(const fs::Path& a) { return fs::Path(a.string() + ".meta"); }
AssetMeta LoadMeta(const fs::Path& a) {
    fs::Path mp = MetaPathFor(a);
    if (!fs::IsFile(mp)) return {};
    try { return AssetMeta::FromJson(Json::parse(fs::ReadText(mp))); } catch (...) { return {}; }
}
bool SaveMeta(const fs::Path& a, const AssetMeta& m) { return fs::WriteText(MetaPathFor(a), m.ToJson().dump(2)); }

uint64_t HashFile(const fs::Path& p) {
    auto data = fs::ReadBinary(p);
    if (data.empty() && !fs::IsFile(p)) return 0;
    uint64_t h = 1469598103934665603ull;
    for (uint8_t b : data) { h ^= b; h *= 1099511628211ull; }
    return h ? h : 1;
}

// ---------------------------------------------------------------- database
bool AssetDatabase::IsTextAsset(AssetType t) const {
    return t == AssetType::Scene || t == AssetType::Prefab || t == AssetType::Weapon || t == AssetType::UI ||
           t == AssetType::Script || t == AssetType::Material;
}

void AssetDatabase::Scan(const fs::Path& root) {
    m_root = root;
    m_entries.clear();
    fs::Path assets = root / "Assets";
    if (!fs::IsDirectory(assets)) return;
    for (const auto& e : fs::ListDirectory(assets, true)) {
        if (e.isDirectory || ExtOf(e.name) == "meta") continue;
        AssetEntry a;
        a.ref = fs::NormalizeSlashes(fs::Relative(e.path, root));
        a.name = e.name; a.size = e.size; a.modified = e.modified;
        a.type = ClassifyAssetType(e.name);
        AssetMeta m = LoadMeta(e.path);
        a.favorite = m.favorite; a.tags = m.tags;
        m_entries.push_back(std::move(a));
    }
    std::sort(m_entries.begin(), m_entries.end(), [](const AssetEntry& a, const AssetEntry& b) { return a.ref < b.ref; });
}

const AssetEntry* AssetDatabase::Find(const std::string& ref) const {
    for (const auto& e : m_entries) if (e.ref == ref) return &e;
    return nullptr;
}

std::vector<std::string> AssetDatabase::Folders() const {
    std::set<std::string> out;
    for (const auto& e : m_entries) {
        size_t p = e.ref.find('/');
        while ((p = e.ref.find('/', p + 1)) != std::string::npos) out.insert(e.ref.substr(0, p));
    }
    if (fs::IsDirectory(m_root / "Assets"))
        for (const auto& d : fs::ListDirectory(m_root / "Assets", true))
            if (d.isDirectory) out.insert(fs::NormalizeSlashes(fs::Relative(d.path, m_root)));
    return {out.begin(), out.end()};
}

std::vector<AssetEntry> AssetDatabase::Search(const AssetQuery& q) const {
    std::vector<AssetEntry> out;
    std::string t = Low(q.text), folder = q.folder;
    if (!folder.empty() && folder.back() != '/') folder += '/';
    for (const auto& e : m_entries) {
        if (q.favoritesOnly && !e.favorite) continue;
        if (!q.types.empty() && std::find(q.types.begin(), q.types.end(), e.type) == q.types.end()) continue;
        if (!folder.empty()) {
            if (e.ref.rfind(folder, 0) != 0) continue;
            if (!q.recursive && e.ref.find('/', folder.size()) != std::string::npos) continue;
        }
        if (!t.empty()) {
            bool hit = Low(e.name).find(t) != std::string::npos || Low(e.ref).find(t) != std::string::npos;
            for (const auto& tag : e.tags) if (Low(tag).find(t) != std::string::npos) hit = true;
            if (!hit) continue;
        }
        out.push_back(e);
    }
    return out;
}

std::vector<std::string> AssetDatabase::DependenciesOf(const std::string& ref) const {
    std::vector<std::string> out;
    const AssetEntry* a = Find(ref);
    if (!a || !IsTextAsset(a->type)) return out;
    std::string text = fs::ReadText(m_root / ref);
    std::set<std::string> seen;
    // Every quoted token that looks like "Assets/...ext" is a reference.
    for (size_t i = 0; i < text.size(); ++i) {
        char q = text[i];
        if (q != '"' && q != '\'') continue;
        size_t e = text.find(q, i + 1);
        if (e == std::string::npos) break;
        std::string s = text.substr(i + 1, e - i - 1);
        i = e;
        if (s.rfind("Assets/", 0) == 0 && s.size() < 260 && s.find('\n') == std::string::npos &&
            s.find('.') != std::string::npos && s != ref && seen.insert(s).second)
            out.push_back(s);
    }
    return out;
}

std::vector<std::string> AssetDatabase::DependentsOf(const std::string& ref) const {
    std::vector<std::string> out;
    for (const auto& e : m_entries) {
        if (!IsTextAsset(e.type)) continue;
        auto d = DependenciesOf(e.ref);
        if (std::find(d.begin(), d.end(), ref) != d.end()) out.push_back(e.ref);
    }
    return out;
}

std::vector<AssetIssue> AssetDatabase::FindMissing() const {
    std::vector<AssetIssue> out;
    for (const auto& e : m_entries)
        for (const auto& d : DependenciesOf(e.ref))
            if (!fs::Exists(m_root / d)) out.push_back({e.ref, true, "missing asset: " + d});
    return out;
}

std::vector<std::vector<std::string>> AssetDatabase::FindDuplicates() const {
    std::map<uint64_t, std::vector<const AssetEntry*>> bySize;
    for (const auto& e : m_entries) if (e.size > 0) bySize[e.size].push_back(&e);
    std::vector<std::vector<std::string>> out;
    for (auto& [sz, list] : bySize) {
        if (list.size() < 2) continue;
        std::map<uint64_t, std::vector<std::string>> byHash;
        for (auto* e : list) byHash[HashFile(m_root / e->ref)].push_back(e->ref);
        for (auto& [h, refs] : byHash) if (h && refs.size() > 1) out.push_back(refs);
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<AssetIssue> AssetDatabase::Validate() const {
    std::vector<AssetIssue> out;
    for (const auto& e : m_entries) {
        fs::Path p = m_root / e.ref;
        std::string ext = ExtOf(e.name);
        if (e.size == 0) { out.push_back({e.ref, false, "file is empty"}); continue; }
        if (e.size > kMaxReasonable) out.push_back({e.ref, false, "file is larger than 512 MB"});
        bool json = e.type == AssetType::Scene || e.type == AssetType::Prefab || e.type == AssetType::Weapon ||
                    e.type == AssetType::UI || e.type == AssetType::Material || ext == "json";
        if (json) {
            try { Json::parse(fs::ReadText(p)); }
            catch (const std::exception& ex) { out.push_back({e.ref, true, std::string("invalid JSON: ") + ex.what()}); }
        } else if (e.type == AssetType::Model) {
            ModelInfo mi = InspectModelFile(p);
            if (!mi.ok) out.push_back({e.ref, true, "model failed to parse: " + mi.error});
            else if (mi.triangles == 0) out.push_back({e.ref, false, "model has no triangles"});
        } else if (e.type == AssetType::Texture) {
            auto d = fs::ReadBinary(p);
            bool sig = (ext == "png" && d.size() > 8 && d[1] == 'P' && d[2] == 'N' && d[3] == 'G') ||
                       ((ext == "jpg" || ext == "jpeg") && d.size() > 3 && d[0] == 0xFF && d[1] == 0xD8) ||
                       (ext == "bmp" && d.size() > 2 && d[0] == 'B' && d[1] == 'M') || ext == "tga";
            if (!sig) out.push_back({e.ref, true, "file contents do not match ." + ext});
        } else if (e.type == AssetType::Audio) {
            auto d = fs::ReadBinary(p);
            bool sig = (ext == "wav" && d.size() > 12 && d[0] == 'R' && d[1] == 'I' && d[2] == 'F' && d[3] == 'F') ||
                       (ext == "ogg" && d.size() > 4 && d[0] == 'O' && d[1] == 'g' && d[2] == 'g') ||
                       (ext == "mp3" && d.size() > 3 && ((d[0] == 'I' && d[1] == 'D' && d[2] == '3') || d[0] == 0xFF));
            if (!sig) out.push_back({e.ref, true, "file contents do not match ." + ext});
        } else if (e.type == AssetType::Font) {
            auto d = fs::ReadBinary(p);
            bool sig = d.size() > 4 && ((d[0] == 0 && d[1] == 1 && d[2] == 0 && d[3] == 0) || (d[0] == 'O' && d[1] == 'T' && d[2] == 'T' && d[3] == 'O') ||
                                        (d[0] == 't' && d[1] == 'r' && d[2] == 'u' && d[3] == 'e'));
            if (!sig) out.push_back({e.ref, true, "not a valid TrueType/OpenType font"});
        }
    }
    for (auto& m : FindMissing()) out.push_back(m);
    return out;
}

std::vector<std::string> AssetDatabase::FindUnused() const {
    std::set<std::string> used;
    for (const auto& e : m_entries) for (const auto& d : DependenciesOf(e.ref)) used.insert(d);
    std::vector<std::string> out;
    for (const auto& e : m_entries) {
        bool root = e.type == AssetType::Scene || e.type == AssetType::Script || e.type == AssetType::UI ||
                    e.type == AssetType::Data || e.type == AssetType::Other;
        if (!root && !used.count(e.ref)) out.push_back(e.ref);
    }
    return out;
}

std::vector<std::string> AssetDatabase::NeedsReimport() const {
    std::vector<std::string> out;
    for (const auto& e : m_entries) {
        if (e.type != AssetType::Model && e.type != AssetType::Texture && e.type != AssetType::Audio && e.type != AssetType::Font) continue;
        AssetMeta m = LoadMeta(m_root / e.ref);
        if (m.importedHash && m.importedHash != HashFile(m_root / e.ref)) out.push_back(e.ref);
    }
    return out;
}

bool AssetDatabase::MarkImported(const std::string& ref, const ImportSettings* s) {
    fs::Path p = m_root / ref;
    if (!fs::IsFile(p)) return false;
    AssetMeta m = LoadMeta(p);
    if (s) m.import = *s;
    m.importedHash = HashFile(p);
    return SaveMeta(p, m);
}

// ---------------------------------------------------------------- history
void AssetHistory::Push(const std::string& ref) {
    m_recent.erase(std::remove(m_recent.begin(), m_recent.end(), ref), m_recent.end());
    m_recent.insert(m_recent.begin(), ref);
    if (m_recent.size() > 20) m_recent.resize(20);
}
void AssetHistory::Load(const fs::Path& root) {
    m_recent.clear();
    fs::Path p = root / ".strata_recent_assets.json";
    if (!fs::IsFile(p)) return;
    try { m_recent = Json::parse(fs::ReadText(p)).get<std::vector<std::string>>(); } catch (...) { m_recent.clear(); }
}
void AssetHistory::Save(const fs::Path& root) const { fs::WriteText(root / ".strata_recent_assets.json", Json(m_recent).dump()); }

// ---------------------------------------------------------------- batch import
static const char* SubdirFor(AssetType t) {
    switch (t) {
    case AssetType::Model: return "Models";   case AssetType::Texture: return "Textures";
    case AssetType::Audio: return "Audio";    case AssetType::Font: return "Fonts";
    case AssetType::Script: return "Scripts"; case AssetType::UI: return "UI";
    case AssetType::Shader: return "Shaders"; default: return "";
    }
}

std::vector<ImportResult> BatchImport(const fs::Path& root, const std::vector<std::string>& sources, const std::string& forced) {
    std::vector<ImportResult> out;
    for (const auto& src : sources) {
        ImportResult r; r.source = src;
        fs::Path sp(src);
        AssetType t = ClassifyAssetType(src);
        if (!fs::IsFile(sp)) r.error = "source file not found";
        else if (t == AssetType::Other || t == AssetType::Folder) r.error = "unsupported file type";
        else {
            std::string sub = forced.empty() ? SubdirFor(t) : forced;
            fs::Path dir = root / "Assets" / sub;
            fs::CreateDirectories(dir);
            std::string stem = fs::Stem(sp), ext = fs::Extension(sp);
            fs::Path dst = dir / (stem + "." + ext);
            for (int n = 1; fs::Exists(dst); ++n) dst = dir / (stem + "_" + std::to_string(n) + "." + ext);
            if (!fs::Copy(sp, dst)) r.error = "copy failed";
            else {
                r.ok = true;
                r.ref = fs::NormalizeSlashes(fs::Relative(dst, root));
                AssetMeta m; m.importedHash = HashFile(dst);
                if (t == AssetType::Texture && fs::Extension(sp) == "png") m.import.generateMips = true;
                SaveMeta(dst, m);
            }
        }
        out.push_back(std::move(r));
    }
    return out;
}

std::vector<std::string> CollectImportable(const fs::Path& folder, bool recursive) {
    std::vector<std::string> out;
    for (const auto& e : fs::ListDirectory(folder, recursive)) {
        if (e.isDirectory) continue;
        AssetType t = ClassifyAssetType(e.name);
        if (t == AssetType::Model || t == AssetType::Texture || t == AssetType::Audio || t == AssetType::Font)
            out.push_back(e.path.string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

// ---------------------------------------------------------------- model inspection
namespace {
void ExtendBounds(ModelInfo& m, bool& first, const Vec3& v) {
    if (first) { m.boundsMin = m.boundsMax = v; first = false; return; }
    m.boundsMin.x = std::min(m.boundsMin.x, v.x); m.boundsMin.y = std::min(m.boundsMin.y, v.y); m.boundsMin.z = std::min(m.boundsMin.z, v.z);
    m.boundsMax.x = std::max(m.boundsMax.x, v.x); m.boundsMax.y = std::max(m.boundsMax.y, v.y); m.boundsMax.z = std::max(m.boundsMax.z, v.z);
}

ModelInfo InspectObj(const std::string& text) {
    ModelInfo m; m.format = "OBJ";
    bool first = true; std::set<std::string> mats, tex;
    size_t pos = 0; std::set<std::string> objects;
    while (pos < text.size()) {
        size_t e = text.find('\n', pos);
        std::string ln = text.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        pos = e == std::string::npos ? text.size() : e + 1;
        while (!ln.empty() && (ln.back() == '\r' || ln.back() == ' ')) ln.pop_back();
        if (ln.size() < 3) continue;
        if (ln[0] == 'v' && ln[1] == ' ') {
            float x = 0, y = 0, z = 0;
            if (std::sscanf(ln.c_str() + 2, "%f %f %f", &x, &y, &z) == 3) { ++m.vertices; ExtendBounds(m, first, {x, y, z}); }
        } else if (ln[0] == 'f' && ln[1] == ' ') {
            int n = 0; size_t i = 2;
            while (i < ln.size()) {
                while (i < ln.size() && ln[i] == ' ') ++i;
                if (i >= ln.size()) break;
                ++n;
                while (i < ln.size() && ln[i] != ' ') ++i;
            }
            if (n >= 3) { m.triangles += n - 2; }
        } else if (ln.rfind("usemtl ", 0) == 0) mats.insert(ln.substr(7));
        else if (ln.rfind("mtllib ", 0) == 0) tex.insert(ln.substr(7));
        else if ((ln[0] == 'o' || ln[0] == 'g') && ln[1] == ' ') objects.insert(ln.substr(2));
    }
    if (m.vertices == 0) { m.error = "no vertices"; return m; }
    m.ok = true;
    m.meshes = std::max<int>(1, (int)objects.size());
    m.primitives = m.meshes;
    m.materials = (int)mats.size();
    m.materialNames.assign(mats.begin(), mats.end());
    m.textureRefs.assign(tex.begin(), tex.end());   // referenced .mtl libraries
    m.textures = 0;
    return m;
}

int CountOf(const Json& j, const char* k) { return j.contains(k) && j[k].is_array() ? (int)j[k].size() : 0; }

ModelInfo InspectGltf(const Json& g) {
    ModelInfo m; m.format = "glTF";
    if (!g.is_object() || !g.contains("asset")) { m.error = "missing glTF asset header"; return m; }
    bool first = true;
    m.meshes = CountOf(g, "meshes");
    m.textures = CountOf(g, "images");
    m.materials = CountOf(g, "materials");
    m.skins = CountOf(g, "skins");
    m.animations = CountOf(g, "animations");
    if (g.contains("skins")) for (const auto& s : g["skins"]) m.joints += s.contains("joints") ? (int)s["joints"].size() : 0;
    if (g.contains("materials"))
        for (size_t i = 0; i < g["materials"].size(); ++i)
            m.materialNames.push_back(GetOr<std::string>(g["materials"][i], "name", "material_" + std::to_string(i)));
    if (g.contains("images"))
        for (const auto& im : g["images"]) {
            std::string u = GetOr<std::string>(im, "uri", "");
            m.textureRefs.push_back(u.rfind("data:", 0) == 0 ? "(embedded)" : u.empty() ? "(buffer view)" : u);
        }
    if (g.contains("animations"))
        for (size_t i = 0; i < g["animations"].size(); ++i) {
            const auto& a = g["animations"][i];
            m.animationNames.push_back(GetOr<std::string>(a, "name", "animation_" + std::to_string(i)));
            float dur = 0;
            if (a.contains("samplers") && g.contains("accessors"))
                for (const auto& sm : a["samplers"]) {
                    int in = GetOr<int>(sm, "input", -1);
                    if (in >= 0 && in < (int)g["accessors"].size()) {
                        const auto& acc = g["accessors"][in];
                        if (acc.contains("max") && acc["max"].is_array() && !acc["max"].empty() && acc["max"][0].is_number())
                            dur = std::max(dur, acc["max"][0].get<float>());
                    }
                }
            m.animationDurations.push_back(dur);
        }
    if (g.contains("meshes") && g.contains("accessors"))
        for (const auto& mesh : g["meshes"]) {
            if (!mesh.contains("primitives")) continue;
            for (const auto& pr : mesh["primitives"]) {
                ++m.primitives;
                int mode = GetOr<int>(pr, "mode", 4);
                int posAcc = pr.contains("attributes") ? GetOr<int>(pr["attributes"], "POSITION", -1) : -1;
                int vcount = 0;
                if (posAcc >= 0 && posAcc < (int)g["accessors"].size()) {
                    const auto& a = g["accessors"][posAcc];
                    vcount = GetOr<int>(a, "count", 0);
                    m.vertices += vcount;
                    if (a.contains("min") && a.contains("max") && a["min"].size() >= 3 && a["max"].size() >= 3) {
                        ExtendBounds(m, first, {a["min"][0].get<float>(), a["min"][1].get<float>(), a["min"][2].get<float>()});
                        ExtendBounds(m, first, {a["max"][0].get<float>(), a["max"][1].get<float>(), a["max"][2].get<float>()});
                    }
                }
                int idx = GetOr<int>(pr, "indices", -1);
                int n = vcount;
                if (idx >= 0 && idx < (int)g["accessors"].size()) n = GetOr<int>(g["accessors"][idx], "count", 0);
                if (mode == 4) m.triangles += n / 3;
                else if (mode == 5 || mode == 6) m.triangles += std::max(0, n - 2);
            }
        }
    m.ok = true;
    return m;
}
} // namespace

ModelInfo InspectModelText(const std::string& ext, const std::string& text, const std::vector<uint8_t>*) {
    std::string e = Low(ext);
    if (e == "obj") return InspectObj(text);
    if (e == "gltf") {
        try { return InspectGltf(Json::parse(text)); }
        catch (const std::exception& ex) { ModelInfo m; m.format = "glTF"; m.error = ex.what(); return m; }
    }
    ModelInfo m; m.error = "unsupported model format ." + e; return m;
}

ModelInfo InspectModelFile(const fs::Path& file) {
    std::string e = fs::Extension(file);
    if (e == "glb") {
        ModelInfo m; m.format = "GLB";
        auto d = fs::ReadBinary(file);
        auto u32 = [&](size_t o) { return (uint32_t)d[o] | ((uint32_t)d[o + 1] << 8) | ((uint32_t)d[o + 2] << 16) | ((uint32_t)d[o + 3] << 24); };
        if (d.size() < 20 || u32(0) != 0x46546C67u) { m.error = "not a GLB file"; return m; }
        uint32_t len = u32(12), type = u32(16);
        if (type != 0x4E4F534Au || 20 + (size_t)len > d.size()) { m.error = "missing or truncated JSON chunk"; return m; }
        try {
            m = InspectGltf(Json::parse(std::string(d.begin() + 20, d.begin() + 20 + len)));
            m.format = "GLB";
        } catch (const std::exception& ex) { m.error = ex.what(); }
        return m;
    }
    if (!fs::IsFile(file)) { ModelInfo m; m.error = "file not found"; return m; }
    return InspectModelText(e, fs::ReadText(file));
}

} // namespace strata
