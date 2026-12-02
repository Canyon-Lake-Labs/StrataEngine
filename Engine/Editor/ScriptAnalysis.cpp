// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Block structure analysis for the script editor: folding, formatting, lint, completion.
#include "Editor/ScriptTools.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>

namespace strata {

namespace {
bool IdChar(char c) { return std::isalnum((unsigned char)c) || c == '_'; }

struct Block { std::string kind; int line; };

// Walks tokens tracking block structure. `onLine` receives, per line, the indent depth.
struct Structure {
    std::vector<FoldRegion> folds;
    std::vector<Diagnostic> problems;
    std::vector<int> lineDepth;     // indent depth per line (-1 = inside a multi-line token)
    int lines = 1;
};

Structure Analyze(const std::string& s) {
    Structure st;
    for (char c : s) if (c == '\n') ++st.lines;
    st.lineDepth.assign(st.lines, -2);   // -2 = no token starts here (blank)
    auto toks = TokenizeLua(s);
    std::vector<Block> stack;
    bool loopHeader = false;
    int lastLine = -1;
    auto word = [&](const LuaToken& t) { return s.substr(t.start, t.len); };
    for (const auto& t : toks) {
        int line = LineOfOffset(s, t.start);
        int endLine = LineOfOffset(s, t.start + t.len);
        std::string w = word(t);
        bool kw = t.kind == TokKind::Keyword, punct = t.kind == TokKind::Punct;
        bool closer = (kw && (w == "end" || w == "until" || w == "else" || w == "elseif")) || (punct && (w == "}" ));
        if (line != lastLine) {
            int d = (int)stack.size();
            if (closer && d > 0) --d;
            st.lineDepth[line] = d;
            lastLine = line;
        }
        for (int l = line + 1; l <= endLine && l < st.lines; ++l) st.lineDepth[l] = -1;   // verbatim
        if (kw) {
            if (w == "for" || w == "while") { loopHeader = true; stack.push_back({w, line}); }
            else if (w == "do") { if (loopHeader) loopHeader = false; else stack.push_back({w, line}); }
            else if (w == "function" || w == "if" || w == "repeat") stack.push_back({w, line});
            else if (w == "end" || w == "until") {
                const bool until = w == "until";
                if (stack.empty() || (until != (stack.back().kind == "repeat")) || stack.back().kind == "{") {
                    st.problems.push_back({line, true, "Unexpected '" + w + "'"});
                } else {
                    if (line > stack.back().line) st.folds.push_back({stack.back().line, line});
                    stack.pop_back();
                }
            }
        } else if (punct && w == "{") stack.push_back({"{", line});
        else if (punct && w == "}") {
            if (stack.empty() || stack.back().kind != "{") st.problems.push_back({line, true, "Unexpected '}'"});
            else { if (line > stack.back().line) st.folds.push_back({stack.back().line, line}); stack.pop_back(); }
        }
    }
    for (const auto& b : stack)
        st.problems.push_back({b.line, true, "Unclosed '" + b.kind + "' (missing " + (b.kind == "repeat" ? "'until'" : b.kind == "{" ? "'}'" : "'end'") + ")"});
    std::sort(st.folds.begin(), st.folds.end(), [](const FoldRegion& a, const FoldRegion& b) { return a.startLine < b.startLine; });
    return st;
}
} // namespace

std::vector<FoldRegion> FindFoldRegions(const std::string& text) { return Analyze(text).folds; }

std::string FormatLua(const std::string& text, int indentWidth) {
    Structure st = Analyze(text);
    std::string out; size_t pos = 0; int line = 0;
    while (pos <= text.size()) {
        size_t e = text.find('\n', pos);
        std::string ln = text.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        size_t a = ln.find_first_not_of(" \t");
        int d = line < (int)st.lineDepth.size() ? st.lineDepth[line] : -2;
        if (a == std::string::npos) ln.clear();                       // blank: drop whitespace
        else if (d >= 0) {
            size_t z = ln.find_last_not_of(" \t");
            ln = std::string((size_t)d * indentWidth, ' ') + ln.substr(a, z - a + 1);
        }
        // d == -1: inside a multi-line string/comment, kept verbatim
        out += ln;
        ++line;
        if (e == std::string::npos) break;
        out += '\n';
        pos = e + 1;
    }
    while (!out.empty() && (out.back() == '\n')) out.pop_back();
    out += '\n';
    return out;
}

Diagnostic ParseLuaError(const std::string& msg) {
    Diagnostic d; d.error = true; d.line = -1; d.message = msg;
    // "<chunk>:<line>: message" - the chunk name may itself contain ':' (Windows paths), so scan for ":<digits>:".
    for (size_t i = 0; i + 2 < msg.size(); ++i) {
        if (msg[i] != ':' || !std::isdigit((unsigned char)msg[i + 1])) continue;
        size_t j = i + 1;
        while (j < msg.size() && std::isdigit((unsigned char)msg[j])) ++j;
        if (j < msg.size() && msg[j] == ':') {
            d.line = std::atoi(msg.substr(i + 1, j - i - 1).c_str()) - 1;
            size_t m = j + 1;
            while (m < msg.size() && msg[m] == ' ') ++m;
            d.message = msg.substr(m);
            if (d.line < 0) d.line = 0;
            return d;
        }
    }
    return d;
}

std::vector<Diagnostic> LintLua(const std::string& s) {
    Structure st = Analyze(s);
    std::vector<Diagnostic> out = st.problems;
    auto t = TokenizeLua(s);
    auto word = [&](size_t i) { return s.substr(t[i].start, t[i].len); };
    std::set<std::string> declared = {"self", "dt", "other", "init", "update", "onCollision"};
    // Declarations: local lists, function names, parameters, for-variables.
    for (size_t i = 0; i < t.size(); ++i) {
        std::string w = word(i);
        if (t[i].kind != TokKind::Keyword) continue;
        auto takeList = [&](size_t j) {
            while (j < t.size() && t[j].kind == TokKind::Ident) {
                declared.insert(word(j)); ++j;
                if (j < t.size() && word(j) == ",") ++j; else break;
            }
        };
        if (w == "local") { if (i + 1 < t.size() && word(i + 1) == "function") takeList(i + 2); else takeList(i + 1); }
        else if (w == "for") takeList(i + 1);
        else if (w == "function") {
            size_t j = i + 1;
            while (j < t.size() && word(j) != "(") { if (t[j].kind == TokKind::Ident) declared.insert(word(j)); ++j; }
            ++j;
            while (j < t.size() && word(j) != ")") { if (t[j].kind == TokKind::Ident) declared.insert(word(j)); ++j; }
        }
    }
    // Assignments to names that are never declared, inside a function, are accidental globals.
    int fnDepth = 0; std::vector<std::string> ks;
    for (size_t i = 0; i < t.size(); ++i) {
        std::string w = word(i);
        if (t[i].kind == TokKind::Keyword) {
            if (w == "function") { ks.push_back("function"); ++fnDepth; }
            else if (w == "if" || w == "repeat") ks.push_back(w);
            else if (w == "for" || w == "while") ks.push_back("loop");
            else if (w == "do") { if (ks.empty() || ks.back() != "loop") ks.push_back("do"); else ks.back() = "loopdo"; }
            else if (w == "end" || w == "until") {
                if (!ks.empty()) { if (ks.back() == "function") --fnDepth; ks.pop_back(); }
            }
        } else if (w == "{") ks.push_back("{");
        else if (w == "}") { if (!ks.empty()) ks.pop_back(); }
        if (t[i].kind != TokKind::Ident || fnDepth == 0 || !ks.size() || ks.back() == "{") continue;
        if (i + 1 >= t.size() || word(i + 1) != "=" || (i + 2 < t.size() && word(i + 2) == "=")) continue;
        if (i > 0 && (word(i - 1) == "." || word(i - 1) == ":")) continue;
        if (declared.count(w)) continue;
        out.push_back({LineOfOffset(s, t[i].start), false, "Assignment to undeclared global '" + w + "' (missing 'local'?)"});
    }
    std::sort(out.begin(), out.end(), [](const Diagnostic& a, const Diagnostic& b) { return a.line < b.line; });
    return out;
}

CompletionResult CompleteLua(const std::string& s, int cursor) {
    CompletionResult r;
    cursor = std::max(0, std::min(cursor, (int)s.size()));
    int a = cursor;
    while (a > 0 && IdChar(s[a - 1])) --a;
    r.replaceStart = a;
    std::string prefix = s.substr(a, cursor - a);
    auto low = [](std::string x) { for (auto& c : x) c = (char)std::tolower((unsigned char)c); return x; };
    std::string lp = low(prefix);
    auto matches = [&](const std::string& n) { return lp.empty() || low(n).rfind(lp, 0) == 0; };

    if (a > 0 && (s[a - 1] == '.' || s[a - 1] == ':')) {
        bool colon = s[a - 1] == ':';
        int e = a - 1, b = e;
        while (b > 0 && IdChar(s[b - 1])) --b;
        std::string owner = colon ? "object" : s.substr(b, e - b);
        for (const auto& en : LuaApiCatalog())
            if (owner == en.owner && matches(en.name) && *en.owner)
                r.items.push_back({en.name, en.signature, en.name});
        return r;
    }
    if (prefix.empty()) return r;

    std::set<std::string> seen;
    auto add = [&](const std::string& label, const std::string& detail, const std::string& ins) {
        if (label == prefix || !matches(label) || !seen.insert(label).second) return;
        r.items.push_back({label, detail, ins});
    };
    for (const auto& sn : LuaSnippets()) add(sn.trigger, std::string("snippet: ") + sn.description, sn.body);
    for (const char* k : {"and","break","do","else","elseif","end","false","for","function","goto","if","in","local",
                          "nil","not","or","repeat","return","then","true","until","while"}) add(k, "keyword", k);
    for (const auto& en : LuaApiCatalog()) if (!*en.owner) add(en.name, en.signature, en.name);
    for (const auto& tk : TokenizeLua(s)) {
        if (tk.kind != TokKind::Ident || tk.start + tk.len == cursor) continue;   // skip the word being typed
        add(s.substr(tk.start, tk.len), "in this file", s.substr(tk.start, tk.len));
    }
    if (r.items.size() > 40) r.items.resize(40);
    return r;
}

} // namespace strata
