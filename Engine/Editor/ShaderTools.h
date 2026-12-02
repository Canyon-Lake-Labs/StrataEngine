// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Pure-logic helpers behind the shader editor (no ImGui, no GL): GLSL tokenizer, lint,
// driver log parsing, uniform extraction and templates.
#pragma once

#include "Editor/ScriptTools.h"
#include <string>
#include <vector>

namespace strata {

enum class GlslKind { Ident, Keyword, Type, Builtin, Number, Comment, Preproc, Punct };
struct GlslToken { int start = 0, len = 0; GlslKind kind = GlslKind::Ident; };

// Never throws; unterminated block comments run to end of text.
std::vector<GlslToken> TokenizeGlsl(const std::string& text);

// Structural checks: brace/paren balance, missing main(), missing #version.
std::vector<Diagnostic> LintGlsl(const std::string& text);

// Parses a driver info log into diagnostics (0-based lines, -1 when absent). Handles
// NVIDIA "0(12) : error C0000: msg", Mesa "0:12(5): error: msg" and ANGLE/Intel "ERROR: 0:12: msg".
std::vector<Diagnostic> ParseGlslLog(const std::string& log);

struct ShaderUniform { std::string type, name; float lo = 0, hi = 1; };
// Finds `uniform <type> <name>;` declarations (samplers and matrices are skipped). A trailing
// `// range lo hi` comment sets the slider range.
std::vector<ShaderUniform> ExtractUniforms(const std::string& text);

struct ShaderTemplate { const char* id; const char* title; const char* body; };
// Fragment-shader templates for the preview (vertex stage is a fixed fullscreen triangle).
const std::vector<ShaderTemplate>& ShaderTemplates();
// Vertex shader used by the shader preview.
const char* ShaderPreviewVertexSource();

} // namespace strata
