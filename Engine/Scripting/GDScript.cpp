// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Scripting/GDScript.h"
#include <algorithm>
#include <cctype>
#include <sstream>
#include <vector>

namespace strata {

namespace {

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::string Lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

bool Starts(const std::string& s, const char* p) {
    return s.rfind(p, 0) == 0;
}

bool StartsWord(const std::string& s, const char* word) {
    std::string w = word;
    while (!w.empty() && std::isspace((unsigned char)w.back())) w.pop_back();
    if (!Starts(s, w.c_str())) return false;
    return s.size() == w.size() || !std::isalnum((unsigned char)s[w.size()]);
}

// GDScript uses '#' comments; Lua uses '--'. Respect quoted strings.
std::string StripComment(const std::string& line) {
    bool inSingle = false, inDouble = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '\'' && !inDouble) inSingle = !inSingle;
        else if (c == '"' && !inSingle) inDouble = !inDouble;
        else if (c == '#' && !inSingle && !inDouble)
            return line.substr(0, i) + "--" + line.substr(i + 1);
    }
    return line;
}

std::string ReplaceWord(std::string s, const std::string& from, const std::string& to) {
    size_t p = 0;
    while ((p = s.find(from, p)) != std::string::npos) {
        bool left = p == 0 || !std::isalnum((unsigned char)s[p - 1]);
        size_t e = p + from.size();
        bool right = e >= s.size() || !std::isalnum((unsigned char)s[e]);
        if (left && right) {
            s.replace(p, from.size(), to);
            p += to.size();
        } else p += from.size();
    }
    return s;
}

std::string KeyConstToName(const std::string& expr) {
    std::string out;
    for (size_t i = 0; i < expr.size();) {
        if (expr.compare(i, 4, "KEY_") == 0) {
            size_t j = i + 4;
            while (j < expr.size() && (std::isalnum((unsigned char)expr[j]) || expr[j] == '_')) ++j;
            std::string key = Lower(expr.substr(i + 4, j - (i + 4)));
            out += "\"" + key + "\"";
            i = j;
        } else out += expr[i++];
    }
    return out;
}

// `self.foo(` -> `self:foo(` for the Lua object metatable. Property access
// such as `self.position` is left for the user to replace with a method call.
std::string FixSelfCalls(std::string s) {
    size_t p = 0;
    while ((p = s.find("self.", p)) != std::string::npos) {
        size_t name = p + 5, e = name;
        while (e < s.size() && (std::isalnum((unsigned char)s[e]) || s[e] == '_')) ++e;
        size_t after = e;
        while (after < s.size() && std::isspace((unsigned char)s[after])) ++after;
        if (e > name && after < s.size() && s[after] == '(') s[p + 4] = ':';
        p = e;
    }
    return s;
}

// Applies `fn` to the parts of `s` that are outside quoted strings.
template <class F>
std::string OutsideStrings(const std::string& s, F fn) {
    std::string out, chunk;
    char quote = 0;
    for (char c : s) {
        if (quote) {
            out += c;
            if (c == quote) quote = 0;
        } else if (c == '"' || c == '\'') {
            out += fn(chunk); chunk.clear();
            out += c; quote = c;
        } else chunk += c;
    }
    return out + fn(chunk);
}

// GDScript's C-style operators -> Lua's.
std::string TranslateOperators(const std::string& s) {
    return OutsideStrings(s, [](std::string t) {
        auto rep = [&](const std::string& a, const std::string& b) {
            for (size_t p = t.find(a); p != std::string::npos; p = t.find(a, p + b.size())) t.replace(p, a.size(), b);
        };
        rep("!=", "~=");
        rep("&&", " and ");
        rep("||", " or ");
        for (size_t p = t.find('!'); p != std::string::npos; p = t.find('!', p + 1)) {
            if (p + 1 < t.size() && t[p + 1] == '=') continue;
            t.replace(p, 1, "not ");
        }
        rep("  and  ", " and ");
        rep("  or  ", " or ");
        rep("  not ", " not ");
        return t;
    });
}

std::string TranslateExpr(std::string s) {
    s = TranslateOperators(s);
    s = KeyConstToName(s);
    for (size_t p = s.find(":="); p != std::string::npos; p = s.find(":=", p + 1))
        s.replace(p, 2, "=");
    s = ReplaceWord(s, "Input.is_key_pressed", "Input.keyDown");
    s = ReplaceWord(s, "Input.is_key_down", "Input.keyDown");
    s = ReplaceWord(s, "Input.is_action_pressed", "Input.keyDown");
    s = ReplaceWord(s, "Input.is_action_just_pressed", "Input.keyPressed");
    s = ReplaceWord(s, "Input.get_axis", "Input.axis");
    s = ReplaceWord(s, "get_node", "Scene.find");
    s = ReplaceWord(s, "queue_free", "self:destroy");
    s = ReplaceWord(s, "randf", "math.random");
    s = ReplaceWord(s, "randi", "math.random");
    s = ReplaceWord(s, "delta", "dt");
    s = ReplaceWord(s, "null", "nil");
    s = ReplaceWord(s, "PI", "math.pi");
    s = ReplaceWord(s, "TAU", "math.tau");
    // `$SomeNode` is the GDScript shorthand for get_node("SomeNode").
    size_t dollar = s.find('$');
    while (dollar != std::string::npos) {
        size_t e = dollar + 1;
        while (e < s.size() && (std::isalnum((unsigned char)s[e]) || s[e] == '_' || s[e] == '/')) ++e;
        if (e == dollar + 1) break;
        std::string path = s.substr(dollar + 1, e - dollar - 1);
        s.replace(dollar, e - dollar, "Scene.find(\"" + path + "\")");
        dollar = s.find('$', dollar + 1);
    }
    s = FixSelfCalls(s);
    return s;
}

std::string StripType(std::string s) {
    // Remove `: Type` from a declaration while keeping the default expression.
    size_t colon = s.find(':');
    if (colon == std::string::npos) return s;
    size_t eq = s.find('=', colon);
    if (eq == std::string::npos) return s.substr(0, colon);
    return s.substr(0, colon) + " " + s.substr(eq);
}

std::string ParseArgs(const std::string& raw, bool processCallback) {
    if (processCallback) return "dt";
    std::string args = Trim(raw);
    if (args.empty()) return "";
    std::string out;
    std::stringstream ss(args);
    std::string item;
    bool first = true;
    while (std::getline(ss, item, ',')) {
        item = Trim(StripType(item));
        size_t eq = item.find('=');
        if (eq != std::string::npos) item = Trim(item.substr(0, eq));
        size_t sp = item.find_first_of(" \t");
        if (sp != std::string::npos) item = item.substr(0, sp);
        if (item.empty() || item == "self") continue;
        if (!first) out += ", ";
        out += item;
        first = false;
    }
    return out;
}

struct Block {
    enum Kind { Function, If, ElseIf, Else, Loop } kind;
    int indent;
    int loopId = 0;
    bool usedContinue = false;
};

} // namespace

std::string GDScriptToLua(const std::string& source, std::string* error) {
    if (error) error->clear();
    std::stringstream in(source);
    std::ostringstream out;
    std::vector<Block> blocks;
    int functionDepth = 0;
    std::string line;

    int loopCounter = 0;
    auto closeBlock = [&](const Block& b) {
        if (b.kind == Block::Loop && b.usedContinue)
            out << std::string((size_t)std::max(0, b.indent) + 4, ' ') << "::continue_" << b.loopId << "::\n";
        out << std::string((size_t)std::max(0, b.indent), ' ') << "end\n";
        if (b.kind == Block::Function && functionDepth > 0) --functionDepth;
    };

    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string expanded;
        for (char c : line) {
            if (c == '\t') expanded += "    ";
            else expanded += c;
        }
        size_t indent = 0;
        while (indent < expanded.size() && expanded[indent] == ' ') ++indent;
        std::string body = Trim(expanded);
        if (body.empty()) { out << "\n"; continue; }
        body = StripComment(body);
        body = Trim(body);
        if (body.empty() || Starts(body, "--")) {
            out << std::string(indent, ' ') << body << "\n";
            continue;
        }

        // An annotation such as @export_range(0, 8) belongs to the declaration.
        if (body[0] == '@') {
            size_t v = body.find("var ");
            size_t f = body.find("func ");
            if (v != std::string::npos) body = body.substr(v);
            else if (f != std::string::npos) body = body.substr(f);
            else { out << std::string(indent, ' ') << "-- " << body << "\n"; continue; }
        }

        bool isElse = StartsWord(body, "else") || StartsWord(body, "elif");
        while (!blocks.empty() && indent <= (size_t)blocks.back().indent) {
            if (isElse && indent == (size_t)blocks.back().indent &&
                (blocks.back().kind == Block::If || blocks.back().kind == Block::ElseIf)) {
                blocks.pop_back();   // the incoming else/elif reuses the if frame
                break;
            }
            closeBlock(blocks.back());
            blocks.pop_back();
        }

        if (StartsWord(body, "extends") || StartsWord(body, "class_name") ||
            StartsWord(body, "tool") || StartsWord(body, "signal")) {
            out << std::string(indent, ' ') << "-- " << body << "\n";
            continue;
        }

        if (StartsWord(body, "func")) {
            size_t lp = body.find('('), rp = body.rfind(')');
            std::string name = Trim(body.substr(4, lp == std::string::npos ? std::string::npos : lp - 4));
            size_t arrow = name.find("->");
            if (arrow != std::string::npos) name = Trim(name.substr(0, arrow));
            std::string args = (lp != std::string::npos && rp != std::string::npos)
                               ? body.substr(lp + 1, rp - lp - 1) : "";
            bool process = name == "_process" || name == "_physics_process";
            if (name == "_ready") { name = "init"; args.clear(); }
            else if (process) { name = "update"; args = "dt"; }
            else {
                std::string parsed = ParseArgs(args, false);
                args = parsed.empty() ? "" : parsed;
            }
            out << std::string(indent, ' ') << "function " << name << "(self";
            if (!args.empty()) out << ", " << args;
            out << ")\n";
            blocks.push_back({Block::Function, (int)indent});
            ++functionDepth;
            continue;
        }

        if (StartsWord(body, "if ")) {
            body = TranslateExpr(body);
            if (!body.empty() && body.back() == ':') body.pop_back();
            out << std::string(indent, ' ') << body << " then\n";
            blocks.push_back({Block::If, (int)indent});
            continue;
        }
        if (StartsWord(body, "elif ")) {
            std::string cond = Trim(body.substr(5));
            if (!cond.empty() && cond.back() == ':') cond.pop_back();
            cond = TranslateExpr(cond);
            out << std::string(indent, ' ') << "elseif " << cond << " then\n";
            blocks.push_back({Block::ElseIf, (int)indent});
            continue;
        }
        if (StartsWord(body, "else")) {
            out << std::string(indent, ' ') << "else\n";
            blocks.push_back({Block::Else, (int)indent});
            continue;
        }
        if (StartsWord(body, "for ")) {
            std::string rest = Trim(body.substr(4));
            if (!rest.empty() && rest.back() == ':') rest.pop_back();
            size_t inPos = rest.find(" in ");
            if (inPos != std::string::npos) {
                std::string var = Trim(rest.substr(0, inPos));
                std::string expr = TranslateExpr(Trim(rest.substr(inPos + 4)));
                if (Starts(expr, "range(") && expr.back() == ')') {
                    std::string args = expr.substr(6, expr.size() - 7);
                    std::string a = "0", b;
                    size_t comma = args.find(',');
                    if (comma == std::string::npos) b = Trim(args);
                    else { a = Trim(args.substr(0, comma)); b = Trim(args.substr(comma + 1)); }
                    out << std::string(indent, ' ') << "for " << var << " = " << a << ", (" << b << ")-1 do\n";
                } else {
                    // Arrays iterate by value; a call that already yields an iterator is kept.
                    bool iter = expr.find("pairs(") != std::string::npos;
                    out << std::string(indent, ' ') << "for " << (iter ? var : "_, " + var) << " in "
                        << (iter ? expr : "ipairs(" + expr + ")") << " do\n";
                }
                blocks.push_back({Block::Loop, (int)indent, ++loopCounter, false});
                continue;
            }
            out << std::string(indent, ' ') << "-- unsupported for: " << body << "\n";
            if (error) *error = "unsupported GDScript for-loop";
            continue;
        }
        if (StartsWord(body, "while ")) {
            body = TranslateExpr(body);
            if (!body.empty() && body.back() == ':') body.pop_back();
            out << std::string(indent, ' ') << body << " do\n";
            blocks.push_back({Block::Loop, (int)indent, ++loopCounter, false});
            continue;
        }
        if (StartsWord(body, "var ") || StartsWord(body, "const ")) {
            bool isConst = StartsWord(body, "const ");
            std::string decl = Trim(body.substr(isConst ? 6 : 4));
            decl = StripType(decl);
            size_t eq = decl.find('=');
            std::string name = Trim(eq == std::string::npos ? decl : decl.substr(0, eq));
            std::string value = eq == std::string::npos ? "nil" : TranslateExpr(Trim(decl.substr(eq + 1)));
            // Top-level vars are instance state; locals stay local to callbacks.
            out << std::string(indent, ' ') << (functionDepth > 0 ? "local " : "") << name << " = " << value << "\n";
            continue;
        }
        if (StartsWord(body, "return")) {
            out << std::string(indent, ' ') << TranslateExpr(body) << "\n";
            continue;
        }
        if (StartsWord(body, "pass")) {
            out << std::string(indent, ' ') << "-- pass\n";
            continue;
        }
        if (StartsWord(body, "break")) {
            out << std::string(indent, ' ') << "break\n";
            continue;
        }
        if (StartsWord(body, "continue")) {
            Block* loop = nullptr;
            for (auto it = blocks.rbegin(); it != blocks.rend(); ++it)
                if (it->kind == Block::Loop) { loop = &*it; break; }
            if (loop) {
                loop->usedContinue = true;
                out << std::string(indent, ' ') << "goto continue_" << loop->loopId << "\n";
            } else out << std::string(indent, ' ') << "-- continue outside a loop\n";
            continue;
        }

        // Compound assignment: `a += b` -> `a = a + (b)`.
        for (const char* op : {"+=", "-=", "*=", "/="}) {
            size_t p = body.find(op);
            if (p == std::string::npos || p == 0) continue;
            std::string lhs = Trim(body.substr(0, p)), rhs = Trim(body.substr(p + 2));
            if (lhs.find_first_of("\"'(") != std::string::npos) continue;
            out << std::string(indent, ' ') << TranslateExpr(lhs) << " = " << TranslateExpr(lhs) << " "
                << op[0] << " (" << TranslateExpr(rhs) << ")\n";
            goto handled;
        }
        // Ordinary statement or assignment.
        out << std::string(indent, ' ') << TranslateExpr(body) << "\n";
        handled:;
    }

    while (!blocks.empty()) {
        closeBlock(blocks.back());
        blocks.pop_back();
    }
    return out.str();
}

} // namespace strata
