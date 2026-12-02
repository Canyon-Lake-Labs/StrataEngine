// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Pure-logic helpers behind the script editor (no ImGui): Lua tokenizer, completion,
// folding, formatting, find/replace, navigation, lint, snippets and templates.
#pragma once

#include <string>
#include <vector>

namespace strata {

enum class TokKind { Ident, Keyword, Number, String, Comment, Punct, Api };

struct LuaToken { int start = 0, len = 0; TokKind kind = TokKind::Ident; };

// Splits Lua source into tokens (whitespace is skipped). Never throws; unterminated
// strings/comments run to end of text. Identifiers that are engine globals become Api.
std::vector<LuaToken> TokenizeLua(const std::string& text);

bool IsLuaKeyword(const std::string& w);

// --- Engine API catalog (mirrors Engine/Scripting/ScriptBindings.cpp)
struct ApiEntry {
    const char* owner;      // "" for globals, else "Input", "Scene", "object" ...
    const char* name;
    const char* signature;
    const char* doc;
};
const std::vector<ApiEntry>& LuaApiCatalog();

// --- Completion
struct Completion { std::string label, detail, insert; };
struct CompletionResult { int replaceStart = 0; std::vector<Completion> items; };
// `cursor` is a byte offset. Handles `Table.` / `obj:` member lists, keywords,
// API globals, snippets and identifiers already present in the file.
CompletionResult CompleteLua(const std::string& text, int cursor);

// --- Folding: inclusive 0-based line ranges (start < end).
struct FoldRegion { int startLine = 0, endLine = 0; };
std::vector<FoldRegion> FindFoldRegions(const std::string& text);

// --- Formatting: re-indents by block depth, trims trailing whitespace, ends with one newline.
std::string FormatLua(const std::string& text, int indentWidth = 4);

// --- Find / replace
struct FindOptions { bool caseSensitive = false; bool wholeWord = false; };
std::vector<int> FindAll(const std::string& text, const std::string& query, const FindOptions& o = {});
std::string ReplaceAll(const std::string& text, const std::string& query, const std::string& with,
                       const FindOptions& o = {}, int* count = nullptr);

// --- Navigation (token based: ignores strings and comments). Lines are 0-based, -1 = not found.
int FindDefinitionLine(const std::string& text, const std::string& name);
std::vector<int> FindReferenceLines(const std::string& text, const std::string& name);
std::string WordAt(const std::string& text, int offset);
int LineOfOffset(const std::string& text, int offset);

// --- Diagnostics
struct Diagnostic { int line = 0; bool error = false; std::string message; };   // line is 0-based
// Parses "chunk:12: message" as produced by Lua; line is -1 when absent.
Diagnostic ParseLuaError(const std::string& msg);
// Heuristic warnings (undeclared global assignment, unbalanced blocks).
std::vector<Diagnostic> LintLua(const std::string& text);

// --- Snippets and templates
struct Snippet { const char* trigger; const char* description; const char* body; };
const std::vector<Snippet>& LuaSnippets();
struct ScriptTemplate { const char* id; const char* title; const char* body; };
const std::vector<ScriptTemplate>& LuaTemplates();

} // namespace strata
