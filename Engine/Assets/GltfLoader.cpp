// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Assets/GltfLoader.h"
#include "Core/FileSystem.h"
#include "Core/Json.h"
#include <cstring>

namespace strata {

std::vector<uint8_t> Base64Decode(const std::string& in) {
    std::vector<uint8_t> out;
    uint32_t acc = 0;
    int bits = 0;
    for (char c : in) {
        int v;
        if (c >= 'A' && c <= 'Z') v = c - 'A';
        else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
        else if (c >= '0' && c <= '9') v = c - '0' + 52;
        else if (c == '+' || c == '-') v = 62;
        else if (c == '/' || c == '_') v = 63;
        else continue;   // padding / whitespace
        acc = (acc << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) { bits -= 8; out.push_back((uint8_t)((acc >> bits) & 0xFF)); }
    }
    return out;
}

namespace {

struct Ctx {
    Json doc;
    std::vector<std::vector<uint8_t>> buffers;
    std::vector<Vertex>* verts;
    std::vector<uint32_t>* idx;
    std::string err;
    bool needNormals = false;
};

int CompSize(int ct) {
    switch (ct) { case 5120: case 5121: return 1; case 5122: case 5123: return 2; default: return 4; }
}
int NumComps(const std::string& t) {
    if (t == "SCALAR") return 1; if (t == "VEC2") return 2; if (t == "VEC3") return 3;
    if (t == "VEC4") return 4; if (t == "MAT4") return 16; if (t == "MAT3") return 9; if (t == "MAT2") return 4;
    return 0;
}

// Reads accessor `ai` as floats (normalised ints are scaled to 0..1 / -1..1).
bool ReadAccessor(Ctx& c, int ai, std::vector<float>& out, int& ncomp) {
    if (!c.doc.contains("accessors") || ai < 0 || ai >= (int)c.doc["accessors"].size()) { c.err = "bad accessor"; return false; }
    const Json& a = c.doc["accessors"][ai];
    int ct = a.value("componentType", 5126);
    ncomp = NumComps(a.value("type", std::string("SCALAR")));
    size_t count = a.value("count", (size_t)0);
    bool norm = a.value("normalized", false);
    out.assign(count * (size_t)ncomp, 0.0f);
    if (!a.contains("bufferView")) return true;   // all zeros (sparse unsupported)
    int bvi = a["bufferView"];
    if (bvi < 0 || bvi >= (int)c.doc["bufferViews"].size()) { c.err = "bad bufferView"; return false; }
    const Json& bv = c.doc["bufferViews"][bvi];
    int bi = bv.value("buffer", 0);
    if (bi < 0 || bi >= (int)c.buffers.size()) { c.err = "bad buffer"; return false; }
    const auto& buf = c.buffers[(size_t)bi];
    size_t off = bv.value("byteOffset", (size_t)0) + a.value("byteOffset", (size_t)0);
    size_t esz = (size_t)CompSize(ct) * (size_t)ncomp;
    size_t stride = bv.value("byteStride", (size_t)0);
    if (stride == 0) stride = esz;
    if (count && off + (count - 1) * stride + esz > buf.size()) { c.err = "accessor out of range"; return false; }
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* p = buf.data() + off + i * stride;
        for (int k = 0; k < ncomp; ++k) {
            const uint8_t* q = p + (size_t)k * (size_t)CompSize(ct);
            float v = 0;
            switch (ct) {
            case 5126: { float f; std::memcpy(&f, q, 4); v = f; break; }
            case 5125: { uint32_t u; std::memcpy(&u, q, 4); v = (float)u; break; }
            case 5123: { uint16_t u; std::memcpy(&u, q, 2); v = norm ? u / 65535.0f : (float)u; break; }
            case 5122: { int16_t u; std::memcpy(&u, q, 2); v = norm ? std::max(u / 32767.0f, -1.0f) : (float)u; break; }
            case 5121: v = norm ? *q / 255.0f : (float)*q; break;
            case 5120: { int8_t u = (int8_t)*q; v = norm ? std::max(u / 127.0f, -1.0f) : (float)u; break; }
            default: c.err = "unsupported componentType"; return false;
            }
            out[i * (size_t)ncomp + (size_t)k] = v;
        }
    }
    return true;
}

Mat4 NodeMatrix(const Json& n) {
    if (n.contains("matrix") && n["matrix"].is_array() && n["matrix"].size() == 16) {
        Mat4 m;
        for (int i = 0; i < 16; ++i) m.m[i] = n["matrix"][i].get<float>();
        return m;
    }
    Vec3 t(0, 0, 0), s(1, 1, 1);
    Quat q;
    if (n.contains("translation")) t = Vec3(n["translation"][0], n["translation"][1], n["translation"][2]);
    if (n.contains("scale")) s = Vec3(n["scale"][0], n["scale"][1], n["scale"][2]);
    if (n.contains("rotation")) q = Quat(n["rotation"][3], n["rotation"][0], n["rotation"][1], n["rotation"][2]);
    return Mat4::TRS(t, q, s);
}

bool AddPrimitive(Ctx& c, const Json& prim, const Mat4& world) {
    if (prim.value("mode", 4) < 4 || prim.value("mode", 4) > 6) return true;   // points/lines skipped
    if (!prim.contains("attributes") || !prim["attributes"].contains("POSITION")) return true;
    std::vector<float> pos, nrm, uv;
    int np = 0, nn = 0, nu = 0;
    if (!ReadAccessor(c, prim["attributes"]["POSITION"], pos, np) || np != 3) { if (c.err.empty()) c.err = "bad POSITION"; return false; }
    bool hasN = prim["attributes"].contains("NORMAL");
    if (hasN && (!ReadAccessor(c, prim["attributes"]["NORMAL"], nrm, nn) || nn != 3)) { if (c.err.empty()) c.err = "bad NORMAL"; return false; }
    if (prim["attributes"].contains("TEXCOORD_0") && (!ReadAccessor(c, prim["attributes"]["TEXCOORD_0"], uv, nu) || nu != 2)) {
        if (c.err.empty()) c.err = "bad TEXCOORD_0";
        return false;
    }
    size_t vc = pos.size() / 3, base = c.verts->size();
    // Normals transform by the inverse-transpose; for TRS with non-uniform scale
    // normalising TransformDir of the (approximate) inverse is close enough.
    Mat4 inv = world.Inverse();
    for (size_t i = 0; i < vc; ++i) {
        Vertex v;
        v.position = world.TransformPoint(Vec3(pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2]));
        if (hasN) {
            Vec3 n(nrm[i * 3], nrm[i * 3 + 1], nrm[i * 3 + 2]);
            // inverse-transpose: n' = (M^-1)^T n  -> multiply by columns of inv
            Vec3 r(inv.m[0] * n.x + inv.m[1] * n.y + inv.m[2] * n.z,
                   inv.m[4] * n.x + inv.m[5] * n.y + inv.m[6] * n.z,
                   inv.m[8] * n.x + inv.m[9] * n.y + inv.m[10] * n.z);
            v.normal = SafeNormalize(r, Vec3(0, 1, 0));
        }
        if (!uv.empty()) v.uv = Vec2(uv[i * 2], uv[i * 2 + 1]);
        c.verts->push_back(v);
    }
    if (!hasN) c.needNormals = true;
    std::vector<uint32_t> ind;
    if (prim.contains("indices")) {
        std::vector<float> f;
        int nc = 0;
        if (!ReadAccessor(c, prim["indices"], f, nc)) return false;
        for (float x : f) ind.push_back((uint32_t)x);
    } else {
        for (size_t i = 0; i < vc; ++i) ind.push_back((uint32_t)i);
    }
    for (uint32_t i : ind) if (i >= vc) { c.err = "index out of range"; return false; }
    int mode = prim.value("mode", 4);
    auto tri = [&](uint32_t a, uint32_t b, uint32_t d) {
        c.idx->push_back((uint32_t)base + a); c.idx->push_back((uint32_t)base + b); c.idx->push_back((uint32_t)base + d);
    };
    if (mode == 4) { for (size_t i = 0; i + 2 < ind.size(); i += 3) tri(ind[i], ind[i + 1], ind[i + 2]); }
    else if (mode == 5) {
        for (size_t i = 0; i + 2 < ind.size(); ++i)
            (i & 1) ? tri(ind[i + 1], ind[i], ind[i + 2]) : tri(ind[i], ind[i + 1], ind[i + 2]);
    } else { for (size_t i = 2; i < ind.size(); ++i) tri(ind[0], ind[i - 1], ind[i]); }
    return true;
}

bool Walk(Ctx& c, int ni, const Mat4& parent, int depth) {
    if (depth > 64 || ni < 0 || ni >= (int)c.doc["nodes"].size()) { c.err = "bad node graph"; return false; }
    const Json& n = c.doc["nodes"][ni];
    Mat4 w = parent * NodeMatrix(n);
    if (n.contains("mesh") && c.doc.contains("meshes")) {
        int mi = n["mesh"];
        if (mi < 0 || mi >= (int)c.doc["meshes"].size()) { c.err = "bad mesh"; return false; }
        for (const Json& p : c.doc["meshes"][mi].value("primitives", Json::array()))
            if (!AddPrimitive(c, p, w)) return false;
    }
    if (n.contains("children"))
        for (const Json& ch : n["children"]) if (!Walk(c, ch.get<int>(), w, depth + 1)) return false;
    return true;
}

} // namespace

bool ParseGltf(const std::string& jsonText, const std::vector<uint8_t>* glbBin, const std::string& baseDir,
               std::vector<Vertex>& vertices, std::vector<uint32_t>& indices, std::string* error) {
    vertices.clear();
    indices.clear();
    Ctx c;
    c.verts = &vertices;
    c.idx = &indices;
    auto fail = [&](const std::string& m) { if (error) *error = m; return false; };
    try { c.doc = Json::parse(jsonText); } catch (...) { return fail("invalid glTF JSON"); }
    if (!c.doc.is_object() || !c.doc.contains("asset")) return fail("not a glTF document");
    if (c.doc["asset"].value("version", std::string()).rfind("2", 0) != 0) return fail("only glTF 2.0 is supported");
    for (const Json& b : c.doc.value("buffers", Json::array())) {
        std::vector<uint8_t> data;
        if (b.contains("uri")) {
            std::string uri = b["uri"];
            if (uri.rfind("data:", 0) == 0) {
                size_t comma = uri.find(',');
                if (comma == std::string::npos) return fail("bad data URI");
                data = Base64Decode(uri.substr(comma + 1));
            } else {
                if (uri.find("..") != std::string::npos || (!uri.empty() && uri[0] == '/')) return fail("buffer path escapes asset folder: " + uri);
                std::string p = baseDir.empty() ? uri : baseDir + "/" + uri;
                if (!fs::Exists(p)) return fail("buffer not found: " + uri);
                data = fs::ReadBinary(p);
            }
        } else if (glbBin) data = *glbBin;
        else return fail("buffer has no data");
        c.buffers.push_back(std::move(data));
    }
    if (!c.doc.contains("nodes") || !c.doc.contains("meshes")) return fail("glTF contains no meshes");
    std::vector<int> roots;
    int sc = c.doc.value("scene", 0);
    if (c.doc.contains("scenes") && sc >= 0 && sc < (int)c.doc["scenes"].size()) {
        for (const Json& n : c.doc["scenes"][sc].value("nodes", Json::array())) roots.push_back(n.get<int>());
    } else {
        for (int i = 0; i < (int)c.doc["nodes"].size(); ++i) roots.push_back(i);   // flat file without scenes
    }
    for (int r : roots) if (!Walk(c, r, Mat4::Identity(), 0)) return fail(c.err.empty() ? "bad glTF" : c.err);
    if (vertices.empty() || indices.empty()) return fail("glTF contains no triangles");
    if (c.needNormals) {
        // Only recompute if every normal is zero (mixed files keep authored normals).
        for (auto& v : vertices) if (Length(v.normal) < 1e-6f) v.normal = {};
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            Vertex &a = vertices[indices[i]], &b = vertices[indices[i + 1]], &d = vertices[indices[i + 2]];
            if (Length(a.normal) > 1e-6f) continue;
            Vec3 n = Cross(b.position - a.position, d.position - a.position);
            a.normal += n; b.normal += n; d.normal += n;
        }
        for (auto& v : vertices) v.normal = SafeNormalize(v.normal, Vec3(0, 1, 0));
    }
    return true;
}

bool ParseGlb(const std::vector<uint8_t>& d, std::vector<Vertex>& vertices, std::vector<uint32_t>& indices,
              std::string* error) {
    auto fail = [&](const char* m) { if (error) *error = m; return false; };
    auto u32 = [&](size_t o) { uint32_t v; std::memcpy(&v, d.data() + o, 4); return v; };
    if (d.size() < 20 || u32(0) != 0x46546C67) return fail("not a GLB file");
    size_t total = std::min<size_t>(u32(8), d.size());
    size_t o = 12;
    std::string json;
    std::vector<uint8_t> bin;
    bool haveBin = false;
    while (o + 8 <= total) {
        uint32_t len = u32(o), type = u32(o + 4);
        o += 8;
        if (len > total - o) return fail("truncated GLB chunk");
        if (type == 0x4E4F534A) json.assign((const char*)d.data() + o, len);
        else if (type == 0x004E4942 && !haveBin) { bin.assign(d.begin() + (long)o, d.begin() + (long)(o + len)); haveBin = true; }
        o += (len + 3) & ~3u;
    }
    if (json.empty()) return fail("GLB has no JSON chunk");
    return ParseGltf(json, haveBin ? &bin : nullptr, "", vertices, indices, error);
}

bool LoadGltfFile(const std::string& path, std::vector<Vertex>& vertices, std::vector<uint32_t>& indices,
                  std::string* error) {
    if (!fs::Exists(path)) {
        if (error) *error = "file not found: " + path;
        return false;
    }
    std::string ext = fs::Extension(path);
    if (ext == "glb") return ParseGlb(fs::ReadBinary(path), vertices, indices, error);
    size_t slash = path.find_last_of("/\\");
    return ParseGltf(fs::ReadText(path), nullptr, slash == std::string::npos ? "" : path.substr(0, slash),
                     vertices, indices, error);
}

} // namespace strata
