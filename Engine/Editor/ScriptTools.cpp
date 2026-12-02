// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/ScriptTools.h"
#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

namespace strata {

namespace {
bool IdStart(char c) { return std::isalpha((unsigned char)c) || c == '_'; }
bool IdChar(char c) { return std::isalnum((unsigned char)c) || c == '_'; }

bool IsApiGlobal(const std::string& w) {
    for (const auto& e : LuaApiCatalog())
        if (!*e.owner && w == e.name) return true;
    return false;
}

// Long bracket opener "[==[" at i: returns level or -1.
int LongBracket(const std::string& s, size_t i) {
    if (i >= s.size() || s[i] != '[') return -1;
    size_t j = i + 1; int lvl = 0;
    while (j < s.size() && s[j] == '=') { ++lvl; ++j; }
    return (j < s.size() && s[j] == '[') ? lvl : -1;
}
size_t SkipLong(const std::string& s, size_t i, int lvl) {   // i at first '['; returns index after closer
    std::string close = "]" + std::string(lvl, '=') + "]";
    size_t e = s.find(close, i + lvl + 2);
    return e == std::string::npos ? s.size() : e + close.size();
}
} // namespace

bool IsLuaKeyword(const std::string& w) {
    static const std::set<std::string> k = {"and","break","do","else","elseif","end","false","for","function","goto",
        "if","in","local","nil","not","or","repeat","return","then","true","until","while"};
    return k.count(w) > 0;
}

std::vector<LuaToken> TokenizeLua(const std::string& s) {
    std::vector<LuaToken> out;
    size_t i = 0, n = s.size();
    auto push = [&](size_t a, size_t b, TokKind k) { out.push_back({(int)a, (int)(b - a), k}); };
    while (i < n) {
        char c = s[i];
        if (std::isspace((unsigned char)c)) { ++i; continue; }
        if (c == '-' && i + 1 < n && s[i + 1] == '-') {
            size_t a = i; int lvl = LongBracket(s, i + 2);
            if (lvl >= 0) i = SkipLong(s, i + 2, lvl);
            else { while (i < n && s[i] != '\n') ++i; }
            push(a, i, TokKind::Comment); continue;
        }
        if (c == '"' || c == '\'') {
            size_t a = i++;
            while (i < n && s[i] != c && s[i] != '\n') { if (s[i] == '\\' && i + 1 < n) ++i; ++i; }
            if (i < n && s[i] == c) ++i;
            push(a, i, TokKind::String); continue;
        }
        if (c == '[') {
            int lvl = LongBracket(s, i);
            if (lvl >= 0) { size_t a = i; i = SkipLong(s, i, lvl); push(a, i, TokKind::String); continue; }
        }
        if (std::isdigit((unsigned char)c) || (c == '.' && i + 1 < n && std::isdigit((unsigned char)s[i + 1]))) {
            size_t a = i;
            while (i < n && (std::isalnum((unsigned char)s[i]) || s[i] == '.' ||
                   ((s[i] == '+' || s[i] == '-') && (s[i - 1] == 'e' || s[i - 1] == 'E')))) ++i;
            push(a, i, TokKind::Number); continue;
        }
        if (IdStart(c)) {
            size_t a = i;
            while (i < n && IdChar(s[i])) ++i;
            std::string w = s.substr(a, i - a);
            push(a, i, IsLuaKeyword(w) ? TokKind::Keyword : IsApiGlobal(w) ? TokKind::Api : TokKind::Ident);
            continue;
        }
        push(i, i + 1, TokKind::Punct); ++i;
    }
    return out;
}

int LineOfOffset(const std::string& s, int offset) {
    int line = 0;
    for (int i = 0; i < offset && i < (int)s.size(); ++i) if (s[i] == '\n') ++line;
    return line;
}

std::string WordAt(const std::string& s, int off) {
    if (off < 0 || off > (int)s.size()) return "";
    int a = off, b = off;
    while (a > 0 && IdChar(s[a - 1])) --a;
    while (b < (int)s.size() && IdChar(s[b])) ++b;
    return s.substr(a, b - a);
}

// ---------------------------------------------------------------- find / replace
std::vector<int> FindAll(const std::string& text, const std::string& q, const FindOptions& o) {
    std::vector<int> r;
    if (q.empty()) return r;
    auto low = [&](char c) { return o.caseSensitive ? c : (char)std::tolower((unsigned char)c); };
    for (size_t i = 0; i + q.size() <= text.size(); ++i) {
        size_t k = 0;
        while (k < q.size() && low(text[i + k]) == low(q[k])) ++k;
        if (k != q.size()) continue;
        if (o.wholeWord) {
            if (i > 0 && IdChar(text[i - 1])) continue;
            if (i + q.size() < text.size() && IdChar(text[i + q.size()])) continue;
        }
        r.push_back((int)i);
        i += q.size() - 1;
    }
    return r;
}

std::string ReplaceAll(const std::string& text, const std::string& q, const std::string& with,
                       const FindOptions& o, int* count) {
    auto hits = FindAll(text, q, o);
    if (count) *count = (int)hits.size();
    std::string out; size_t pos = 0;
    for (int h : hits) { out.append(text, pos, h - pos); out += with; pos = h + q.size(); }
    out.append(text, pos, std::string::npos);
    return out;
}

// ---------------------------------------------------------------- navigation
int FindDefinitionLine(const std::string& text, const std::string& name) {
    auto t = TokenizeLua(text);
    auto word = [&](size_t i) { return text.substr(t[i].start, t[i].len); };
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i].kind != TokKind::Ident || word(i) != name) continue;
        if (i > 0 && word(i - 1) == "function") return LineOfOffset(text, t[i].start);
        if (i > 0 && word(i - 1) == "local") return LineOfOffset(text, t[i].start);
        // "local a, b = ..." or "name = ..." at statement start
        if (i + 1 < t.size() && word(i + 1) == "=" && (i + 2 >= t.size() || word(i + 2) != "=")) {
            bool stmtStart = i == 0 || t[i - 1].kind == TokKind::Keyword || word(i - 1) == ")" || word(i - 1) == "}" ||
                             LineOfOffset(text, t[i - 1].start) != LineOfOffset(text, t[i].start);
            if (stmtStart) return LineOfOffset(text, t[i].start);
        }
    }
    return -1;
}

std::vector<int> FindReferenceLines(const std::string& text, const std::string& name) {
    std::vector<int> lines;
    for (const auto& tk : TokenizeLua(text)) {
        if ((tk.kind != TokKind::Ident && tk.kind != TokKind::Api) || text.compare(tk.start, tk.len, name) != 0) continue;
        int l = LineOfOffset(text, tk.start);
        if (lines.empty() || lines.back() != l) lines.push_back(l);
    }
    return lines;
}

} // namespace strata
