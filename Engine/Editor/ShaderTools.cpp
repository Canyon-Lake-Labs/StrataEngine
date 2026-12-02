// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/ShaderTools.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>

namespace strata {

namespace {
bool IdStart(char c) { return std::isalpha((unsigned char)c) || c == '_'; }
bool IdChar(char c) { return std::isalnum((unsigned char)c) || c == '_'; }

bool IsKeyword(const std::string& w) {
    static const std::set<std::string> k = {"if","else","for","while","do","return","break","continue","discard",
        "uniform","in","out","inout","const","layout","struct","precision","highp","mediump","lowp","flat",
        "smooth","true","false","switch","case","default"};
    return k.count(w) > 0;
}
bool IsType(const std::string& w) {
    static const std::set<std::string> k = {"void","bool","int","uint","float","vec2","vec3","vec4","ivec2","ivec3",
        "ivec4","uvec2","uvec3","uvec4","bvec2","bvec3","bvec4","mat2","mat3","mat4","sampler2D","samplerCube",
        "sampler3D","sampler2DShadow"};
    return k.count(w) > 0;
}
bool IsBuiltin(const std::string& w) {
    static const std::set<std::string> k = {"sin","cos","tan","asin","acos","atan","pow","exp","log","exp2","log2",
        "sqrt","inversesqrt","abs","sign","floor","ceil","fract","mod","min","max","clamp","mix","step","smoothstep",
        "length","distance","dot","cross","normalize","reflect","refract","texture","texelFetch","dFdx","dFdy",
        "fwidth","transpose","inverse","gl_Position","gl_FragCoord","gl_FragColor","gl_VertexID","gl_PointSize"};
    return k.count(w) > 0;
}
} // namespace

std::vector<GlslToken> TokenizeGlsl(const std::string& s) {
    std::vector<GlslToken> out;
    size_t i = 0, n = s.size();
    auto push = [&](size_t a, size_t b, GlslKind k) { out.push_back({(int)a, (int)(b - a), k}); };
    bool lineStart = true;
    while (i < n) {
        char c = s[i];
        if (c == '\n') { lineStart = true; ++i; continue; }
        if (std::isspace((unsigned char)c)) { ++i; continue; }
        if (c == '/' && i + 1 < n && s[i + 1] == '/') {
            size_t a = i; while (i < n && s[i] != '\n') ++i;
            push(a, i, GlslKind::Comment); continue;
        }
        if (c == '/' && i + 1 < n && s[i + 1] == '*') {
            size_t a = i, e = s.find("*/", i + 2);
            i = e == std::string::npos ? n : e + 2;
            push(a, i, GlslKind::Comment); lineStart = false; continue;
        }
        if (c == '#' && lineStart) {
            size_t a = i;
            while (i < n && s[i] != '\n') {
                if (s[i] == '/' && i + 1 < n && (s[i + 1] == '/' || s[i + 1] == '*')) break;
                ++i;
            }
            push(a, i, GlslKind::Preproc); continue;
        }
        lineStart = false;
        if (std::isdigit((unsigned char)c) || (c == '.' && i + 1 < n && std::isdigit((unsigned char)s[i + 1]))) {
            size_t a = i;
            while (i < n && (std::isalnum((unsigned char)s[i]) || s[i] == '.' ||
                   ((s[i] == '+' || s[i] == '-') && (s[i - 1] == 'e' || s[i - 1] == 'E')))) ++i;
            push(a, i, GlslKind::Number); continue;
        }
        if (IdStart(c)) {
            size_t a = i; while (i < n && IdChar(s[i])) ++i;
            std::string w = s.substr(a, i - a);
            push(a, i, IsKeyword(w) ? GlslKind::Keyword : IsType(w) ? GlslKind::Type
                       : IsBuiltin(w) ? GlslKind::Builtin : GlslKind::Ident);
            continue;
        }
        push(i, i + 1, GlslKind::Punct); ++i;
    }
    return out;
}

std::vector<Diagnostic> LintGlsl(const std::string& s) {
    std::vector<Diagnostic> out;
    auto toks = TokenizeGlsl(s);
    struct Open { char c; int line; };
    std::vector<Open> st;
    bool hasMain = false, hasVersion = false;
    for (size_t i = 0; i < toks.size(); ++i) {
        const auto& t = toks[i];
        int line = LineOfOffset(s, t.start);
        if (t.kind == GlslKind::Preproc && s.compare(t.start, 8, "#version") == 0) hasVersion = true;
        if (t.kind == GlslKind::Ident && s.compare(t.start, t.len, "main") == 0 && i + 1 < toks.size() && s[toks[i + 1].start] == '(')
            hasMain = true;
        if (t.kind != GlslKind::Punct) continue;
        char c = s[t.start];
        if (c == '{' || c == '(' || c == '[') st.push_back({c, line});
        else if (c == '}' || c == ')' || c == ']') {
            char want = c == '}' ? '{' : c == ')' ? '(' : '[';
            if (st.empty() || st.back().c != want) out.push_back({line, true, std::string("Unexpected '") + c + "'"});
            else st.pop_back();
        }
    }
    for (const auto& o : st) out.push_back({o.line, true, std::string("Unclosed '") + o.c + "'"});
    if (!hasMain) out.push_back({0, true, "Missing void main()"});
    if (!hasVersion) out.push_back({0, false, "No #version directive (the engine expects '#version 330 core')"});
    std::sort(out.begin(), out.end(), [](const Diagnostic& a, const Diagnostic& b) { return a.line < b.line; });
    return out;
}

std::vector<Diagnostic> ParseGlslLog(const std::string& log) {
    std::vector<Diagnostic> out;
    size_t pos = 0;
    while (pos < log.size()) {
        size_t e = log.find('\n', pos);
        std::string ln = log.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        pos = e == std::string::npos ? log.size() : e + 1;
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.empty() || ln[0] == '\0') continue;
        Diagnostic d; d.line = -1; d.error = true; d.message = ln;
        auto low = ln; for (auto& c : low) c = (char)std::tolower((unsigned char)c);
        d.error = low.find("warning") == std::string::npos || low.find("error") != std::string::npos;
        auto num = [&](size_t i, size_t& end) { end = i; while (end < ln.size() && std::isdigit((unsigned char)ln[end])) ++end; return end > i ? std::atoi(ln.substr(i, end - i).c_str()) : -1; };
        size_t k, m;
        if (ln.rfind("ERROR:", 0) == 0 || ln.rfind("WARNING:", 0) == 0) {      // ANGLE / Intel: "ERROR: 0:12: msg"
            size_t colon = ln.find(':');
            size_t a = colon + 1; while (a < ln.size() && ln[a] == ' ') ++a;
            int src = num(a, k);
            if (src >= 0 && k < ln.size() && ln[k] == ':') {
                int l = num(k + 1, m);
                if (l >= 0) {
                    d.line = std::max(0, l - 1);
                    size_t b = m; while (b < ln.size() && (ln[b] == ':' || ln[b] == ' ')) ++b;
                    d.message = ln.substr(b);
                }
            }
        } else {
            int src = num(0, k);                                                  // "0(12) : ..." or "0:12(5): ..."
            if (src >= 0 && k < ln.size() && ln[k] == '(') {
                int l = num(k + 1, m);
                if (l >= 0 && m < ln.size() && ln[m] == ')') {
                    d.line = std::max(0, l - 1);
                    size_t b = m + 1; while (b < ln.size() && (ln[b] == ' ' || ln[b] == ':')) ++b;
                    d.message = ln.substr(b);
                }
            } else if (src >= 0 && k < ln.size() && ln[k] == ':') {
                int l = num(k + 1, m);
                if (l >= 0) {
                    d.line = std::max(0, l - 1);
                    size_t b = m; if (b < ln.size() && ln[b] == '(') { while (b < ln.size() && ln[b] != ')') ++b; ++b; }
                    while (b < ln.size() && (ln[b] == ':' || ln[b] == ' ')) ++b;
                    d.message = ln.substr(std::min(b, ln.size()));
                }
            }
        }
        out.push_back(d);
    }
    return out;
}

std::vector<ShaderUniform> ExtractUniforms(const std::string& s) {
    std::vector<ShaderUniform> out;
    auto toks = TokenizeGlsl(s);
    auto word = [&](size_t i) { return s.substr(toks[i].start, toks[i].len); };
    for (size_t i = 0; i + 2 < toks.size(); ++i) {
        if (toks[i].kind != GlslKind::Keyword || word(i) != "uniform") continue;
        size_t j = i + 1;
        while (j < toks.size() && toks[j].kind == GlslKind::Keyword) ++j;     // precision qualifiers
        if (j + 1 >= toks.size() || toks[j].kind != GlslKind::Type || toks[j + 1].kind != GlslKind::Ident) continue;
        ShaderUniform u; u.type = word(j); u.name = word(j + 1);
        if (u.type.rfind("sampler", 0) == 0 || u.type.rfind("mat", 0) == 0) continue;
        // Optional "// range lo hi" on the same line.
        int line = LineOfOffset(s, toks[j].start);
        for (size_t k = j + 2; k < toks.size() && LineOfOffset(s, toks[k].start) == line; ++k)
            if (toks[k].kind == GlslKind::Comment) {
                std::string c = word(k);
                size_t r = c.find("range");
                if (r != std::string::npos) {
                    const char* p = c.c_str() + r + 5; char* e1 = nullptr;
                    float lo = std::strtof(p, &e1);
                    if (e1 != p) { char* e2 = nullptr; float hi = std::strtof(e1, &e2); if (e2 != e1) { u.lo = lo; u.hi = hi; } }
                }
            }
        out.push_back(u);
    }
    return out;
}

const char* ShaderPreviewVertexSource() {
    return "#version 330 core\n"
           "out vec2 vUV;\n"
           "void main() {\n"
           "    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
           "    vUV = p;\n"
           "    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
           "}\n";
}

const std::vector<ShaderTemplate>& ShaderTemplates() {
    static const std::vector<ShaderTemplate> t = {
        {"solid", "Solid colour",
         "#version 330 core\nin vec2 vUV;\nout vec4 FragColor;\nuniform vec3 uColor; // range 0 1\n\nvoid main() {\n    FragColor = vec4(uColor, 1.0);\n}\n"},
        {"gradient", "Animated gradient",
         "#version 330 core\nin vec2 vUV;\nout vec4 FragColor;\nuniform float uTime;\nuniform float uSpeed; // range 0 5\n\nvoid main() {\n    float t = uTime * uSpeed;\n    vec3 c = 0.5 + 0.5 * cos(t + vUV.xyx * 6.2831 + vec3(0.0, 2.0, 4.0));\n    FragColor = vec4(c, 1.0);\n}\n"},
        {"checker", "Checkerboard",
         "#version 330 core\nin vec2 vUV;\nout vec4 FragColor;\nuniform float uScale; // range 1 32\n\nvoid main() {\n    vec2 g = floor(vUV * uScale);\n    float c = mod(g.x + g.y, 2.0);\n    FragColor = vec4(vec3(mix(0.2, 0.9, c)), 1.0);\n}\n"},
        {"vignette", "Vignette",
         "#version 330 core\nin vec2 vUV;\nout vec4 FragColor;\nuniform float uStrength; // range 0 2\n\nvoid main() {\n    float d = distance(vUV, vec2(0.5));\n    float v = 1.0 - smoothstep(0.2, 0.8, d * uStrength);\n    FragColor = vec4(vec3(v), 1.0);\n}\n"},
        {"fresnel", "Fake sphere fresnel",
         "#version 330 core\nin vec2 vUV;\nout vec4 FragColor;\nuniform vec3 uColor; // range 0 1\nuniform float uPower; // range 0.5 8\n\nvoid main() {\n    vec2 p = vUV * 2.0 - 1.0;\n    float r2 = dot(p, p);\n    if (r2 > 1.0) { FragColor = vec4(0.1, 0.1, 0.12, 1.0); return; }\n    float nz = sqrt(1.0 - r2);\n    float f = pow(1.0 - nz, uPower);\n    FragColor = vec4(mix(uColor * 0.3, vec3(1.0), f), 1.0);\n}\n"},
    };
    return t;
}

} // namespace strata
