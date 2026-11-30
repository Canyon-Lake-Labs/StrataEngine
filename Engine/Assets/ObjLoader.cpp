// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Assets/ObjLoader.h"
#include "Core/FileSystem.h"
#include <map>
#include <sstream>
#include <tuple>

namespace strata {

bool ParseObj(const std::string& text, std::vector<Vertex>& vertices, std::vector<uint32_t>& indices,
              std::string* error) {
    vertices.clear();
    indices.clear();
    std::vector<Vec3> pos, nrm;
    std::vector<Vec2> uvs;
    std::map<std::tuple<int, int, int>, uint32_t> cache;
    bool needNormals = false;

    std::istringstream in(text);
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line);
        std::string tag;
        ls >> tag;
        if (tag == "v") { Vec3 p; ls >> p.x >> p.y >> p.z; pos.push_back(p); }
        else if (tag == "vn") { Vec3 n; ls >> n.x >> n.y >> n.z; nrm.push_back(n); }
        else if (tag == "vt") { Vec2 t; ls >> t.x >> t.y; uvs.push_back(t); }
        else if (tag == "f") {
            std::vector<uint32_t> face;
            std::string tok;
            while (ls >> tok) {
                int idx[3] = {0, 0, 0};
                int part = 0;
                size_t i = 0;
                while (i <= tok.size() && part < 3) {
                    size_t j = tok.find('/', i);
                    std::string s = tok.substr(i, j == std::string::npos ? std::string::npos : j - i);
                    if (!s.empty()) {
                        try { idx[part] = std::stoi(s); }
                        catch (...) {
                            if (error) *error = "line " + std::to_string(lineNo) + ": bad face index '" + s + "'";
                            return false;
                        }
                    }
                    ++part;
                    if (j == std::string::npos) break;
                    i = j + 1;
                }
                auto fix = [](int v, size_t n) { return v < 0 ? (int)n + v : v - 1; };
                int pi = fix(idx[0], pos.size());
                int ti = idx[1] ? fix(idx[1], uvs.size()) : -1;
                int ni = idx[2] ? fix(idx[2], nrm.size()) : -1;
                if (pi < 0 || pi >= (int)pos.size() || ti >= (int)uvs.size() || ni >= (int)nrm.size()) {
                    if (error) *error = "line " + std::to_string(lineNo) + ": face index out of range";
                    return false;
                }
                auto key = std::make_tuple(pi, ti, ni);
                auto it = cache.find(key);
                if (it == cache.end()) {
                    Vertex v;
                    v.position = pos[pi];
                    if (ni >= 0) v.normal = nrm[ni]; else needNormals = true;
                    if (ti >= 0) v.uv = uvs[ti];
                    it = cache.emplace(key, (uint32_t)vertices.size()).first;
                    vertices.push_back(v);
                }
                face.push_back(it->second);
            }
            for (size_t k = 2; k < face.size(); ++k) {
                indices.push_back(face[0]);
                indices.push_back(face[k - 1]);
                indices.push_back(face[k]);
            }
        }
    }
    if (vertices.empty() || indices.empty()) {
        if (error) *error = "OBJ contains no faces";
        return false;
    }
    if (needNormals) {
        for (auto& v : vertices) v.normal = {};
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            Vertex &a = vertices[indices[i]], &b = vertices[indices[i + 1]], &c = vertices[indices[i + 2]];
            Vec3 n = Cross(b.position - a.position, c.position - a.position);
            a.normal += n; b.normal += n; c.normal += n;
        }
        for (auto& v : vertices) v.normal = SafeNormalize(v.normal, Vec3(0, 1, 0));
    }
    return true;
}

bool LoadObjFile(const std::string& path, std::vector<Vertex>& vertices, std::vector<uint32_t>& indices,
                 std::string* error) {
    if (!fs::Exists(path)) {
        if (error) *error = "file not found: " + path;
        return false;
    }
    return ParseObj(fs::ReadText(path), vertices, indices, error);
}

} // namespace strata
