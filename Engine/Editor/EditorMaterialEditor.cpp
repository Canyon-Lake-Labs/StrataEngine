// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Material & Shader editor window: PBR parameters, presets, variants, live preview,
// GLSL editing with highlighting, compile errors, uniform sliders and a GL preview.
#include "Editor/EditorApp.h"
#include "Editor/ShaderTools.h"
#include "Renderer/MaterialAsset.h"
#include "Renderer/Shader.h"
#include "Renderer/Texture.h"
#include "Renderer/Framebuffer.h"
#include "Scene/GameObject.h"
#include "Core/FileSystem.h"
#include <glad/gl.h>
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <map>
#include <memory>

namespace strata {

namespace {

struct MatState {
    MaterialAsset asset;
    int variant = -1;                 // -1 = base
    MaterialParams edit;              // working copy (resolved variant)
    bool inited = false;
    std::string path = "Assets/Materials/New.strmat";
    std::string status;
    Texture preview;
    bool previewDirty = true;
    char variantName[64] = "Variant";
};

struct ShaderState {
    std::string text;
    bool inited = false;
    std::string path = "Assets/Shaders/custom.frag";
    std::string status;
    std::string log;                  // driver log of the last compile
    std::vector<Diagnostic> diags;
    bool compiled = false;
    Shader shader;
    Framebuffer fbo;
    std::map<std::string, float> values;
    bool showHighlight = true;
    float time = 0;
};

MatState& M() { static MatState s; return s; }
ShaderState& S() { static ShaderState s; return s; }

ImU32 KindColor(GlslKind k) {
    switch (k) {
    case GlslKind::Keyword: return IM_COL32(86, 156, 214, 255);
    case GlslKind::Type:    return IM_COL32(78, 201, 176, 255);
    case GlslKind::Builtin: return IM_COL32(220, 220, 170, 255);
    case GlslKind::Number:  return IM_COL32(181, 206, 168, 255);
    case GlslKind::Comment: return IM_COL32(106, 153, 85, 255);
    case GlslKind::Preproc: return IM_COL32(197, 134, 192, 255);
    case GlslKind::Punct:   return IM_COL32(180, 180, 180, 255);
    default:                return IM_COL32(212, 212, 212, 255);
    }
}

bool Color3(const char* label, Vec3& c) {
    float v[3] = {c.x, c.y, c.z};
    if (!ImGui::ColorEdit3(label, v)) return false;
    c = {v[0], v[1], v[2]};
    return true;
}

bool MapField(const char* label, std::string& path) {
    return ImGui::InputText(label, &path);
}

void RefreshPreview() {
    auto& m = M();
    auto px = RenderMaterialPreview(m.edit, 192);
    m.preview.LoadFromMemory(px.data(), 192, 192);
    m.previewDirty = false;
}

void LoadEditFromAsset() { auto& m = M(); m.edit = m.asset.Resolve(m.variant); m.previewDirty = true; }

// Writes the working copy back into the base or the selected variant.
void CommitEdit() {
    auto& m = M();
    if (m.variant < 0) m.asset.base = m.edit;
    else {
        MaterialAsset tmp; tmp.base = m.asset.base;
        tmp.AddVariantFrom(m.asset.variants[m.variant].name, m.edit);
        m.asset.variants[m.variant].overrides = tmp.variants.back().overrides;
    }
}

void DrawMaterialTab(EditorApp& app) {
    auto& m = M();
    if (!m.inited) { m.inited = true; m.edit = m.asset.base; }
    bool ch = false;
    ImGui::InputText("Name", &m.asset.name);

    // Variants
    if (ImGui::BeginCombo("Variant", m.variant < 0 ? "Base" : m.asset.variants[m.variant].name.c_str())) {
        if (ImGui::Selectable("Base", m.variant < 0)) { m.variant = -1; LoadEditFromAsset(); }
        for (int i = 0; i < (int)m.asset.variants.size(); ++i)
            if (ImGui::Selectable(m.asset.variants[i].name.c_str(), m.variant == i)) { m.variant = i; LoadEditFromAsset(); }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(120);
    ImGui::InputText("##vn", m.variantName, sizeof(m.variantName));
    ImGui::SameLine();
    if (ImGui::Button("Add Variant")) {
        m.asset.AddVariantFrom(m.variantName, m.edit);
        m.variant = (int)m.asset.variants.size() - 1;
        LoadEditFromAsset();
    }
    if (m.variant >= 0) {
        ImGui::SameLine();
        if (ImGui::Button("Delete")) { m.asset.variants.erase(m.asset.variants.begin() + m.variant); m.variant = -1; LoadEditFromAsset(); }
    }

    // Presets
    if (ImGui::BeginCombo("Preset", "Apply preset...")) {
        for (const auto& p : MaterialPresets())
            if (ImGui::Selectable(p.name)) { m.edit = p.params; ch = true; }
        ImGui::EndCombo();
    }
    ImGui::Separator();

    ch |= Color3("Albedo", m.edit.albedo);
    ch |= ImGui::SliderFloat("Metallic", &m.edit.metallic, 0, 1);
    ch |= ImGui::SliderFloat("Roughness", &m.edit.roughness, 0, 1);
    ch |= Color3("Emission", m.edit.emissive);
    ch |= ImGui::SliderFloat("Opacity", &m.edit.opacity, 0, 1);
    ch |= ImGui::SliderFloat("AO Strength", &m.edit.aoStrength, 0, 1);
    ch |= ImGui::SliderFloat("Normal Strength", &m.edit.normalStrength, 0, 2);
    ch |= ImGui::SliderFloat("Height Scale", &m.edit.heightScale, 0, 0.5f);
    ch |= ImGui::DragFloat("UV Scale", &m.edit.uvScale, 0.05f, 0.01f, 100.0f);
    ch |= ImGui::DragFloat2("UV Offset", &m.edit.uvOffset.x, 0.01f);
    if (ImGui::TreeNode("Texture maps")) {
        ch |= MapField("Albedo##map", m.edit.albedoMap);
        ch |= MapField("Normal##map", m.edit.normalMap);
        ch |= MapField("Roughness##map", m.edit.roughnessMap);
        ch |= MapField("Metallic##map", m.edit.metallicMap);
        ch |= MapField("Emission##map", m.edit.emissiveMap);
        ch |= MapField("AO##map", m.edit.aoMap);
        ch |= MapField("Height##map", m.edit.heightMap);
        ch |= MapField("Opacity##map", m.edit.opacityMap);
        ImGui::TextDisabled("The lit shader currently samples only the albedo map. The others are\nsaved in the .strmat but not rendered yet.");
        ImGui::TreePop();
    }
    if (ch) { CommitEdit(); m.previewDirty = true; }

    // Preview
    if (m.previewDirty) RefreshPreview();
    if (m.preview.Id()) ImGui::Image((ImTextureID)(intptr_t)m.preview.Id(), ImVec2(192, 192), ImVec2(0, 1), ImVec2(1, 0));
    ImGui::SameLine();
    ImGui::TextDisabled("Preview: CPU-rendered\nsphere (not the engine\nrenderer).");

    ImGui::Separator();
    GameObject* o = app.scene.PrimarySelection();
    MeshRenderer* mr = o ? o->Get<MeshRenderer>() : nullptr;
    if (!mr) ImGui::BeginDisabled();
    if (ImGui::Button("Apply to Selected Object")) {
        ApplyToMaterial(m.edit, mr->material);
        app.MarkEdited();
        m.status = "Applied to " + o->name;
    }
    ImGui::SameLine();
    if (ImGui::Button("Load From Selected")) {
        m.edit = ParamsFromMaterial(mr->material);
        CommitEdit();
        m.previewDirty = true;
    }
    if (!mr) ImGui::EndDisabled();

    ImGui::InputText("File", &m.path);
    std::string full = app.project.Valid() ? (app.project.root / m.path).string() : m.path;
    if (ImGui::Button("Save .strmat")) m.status = SaveMaterialAsset(full, m.asset) ? "Saved " + full : "Save failed: " + full;
    ImGui::SameLine();
    if (ImGui::Button("Load .strmat")) {
        MaterialAsset a;
        if (LoadMaterialAsset(full, a)) { m.asset = a; m.variant = -1; LoadEditFromAsset(); m.status = "Loaded " + full; }
        else m.status = "Load failed: " + full;
    }
    if (!m.status.empty()) ImGui::TextWrapped("%s", m.status.c_str());
}

void CompileShader() {
    auto& s = S();
    s.diags = LintGlsl(s.text);
    bool ok = s.shader.Compile(ShaderPreviewVertexSource(), s.text, "shader-editor");
    s.log = s.shader.Log();
    for (auto& d : ParseGlslLog(s.log)) s.diags.push_back(d);
    s.compiled = ok;
    s.status = ok ? "Compiled OK" : "Compile failed";
    s.values.clear();
}

void DrawHighlighted(const std::string& text) {
    auto toks = TokenizeGlsl(text);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    float lh = ImGui::GetTextLineHeight(), cw = ImGui::CalcTextSize("M").x;
    int line = 0, col = 0; size_t ti = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (c == '\n') { ++line; col = 0; continue; }
        if (c == '\r') continue;
        while (ti < toks.size() && (size_t)(toks[ti].start + toks[ti].len) <= i) ++ti;
        GlslKind k = GlslKind::Ident;
        if (ti < toks.size() && (size_t)toks[ti].start <= i) k = toks[ti].kind;
        if (c == '\t') { col += 4; continue; }
        if (c != ' ') dl->AddText(ImVec2(origin.x + col * cw, origin.y + line * lh), KindColor(k), &text[i], &text[i] + 1);
        ++col;
    }
    ImGui::Dummy(ImVec2(0, (line + 1) * lh));
}

void DrawShaderPreview(float w) {
    auto& s = S();
    if (!s.compiled || !s.shader.Valid()) { ImGui::TextDisabled("Compile a valid shader to see the preview."); return; }
    int px = (int)w;
    if (px < 64) px = 64;
    if (s.fbo.Width() != px) { if (s.fbo.Handle()) s.fbo.Resize(px, px); else s.fbo.Create(px, px); }
    s.time += ImGui::GetIO().DeltaTime;
    GLint prevFbo = 0, vp[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    glGetIntegerv(GL_VIEWPORT, vp);
    s.fbo.Bind();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    s.shader.Bind();
    s.shader.SetFloat("uTime", s.time);
    s.shader.SetVec2("uResolution", Vec2((float)px, (float)px));
    for (auto& u : ExtractUniforms(s.text)) {
        float v = s.values.count(u.name) ? s.values[u.name] : u.lo;
        if (u.type == "float") s.shader.SetFloat(u.name.c_str(), v);
        else if (u.type == "int") s.shader.SetInt(u.name.c_str(), (int)v);
    }
    static unsigned int vao = 0;
    if (!vao) glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    ImGui::Image((ImTextureID)(intptr_t)s.fbo.ColorTexture(), ImVec2((float)px, (float)px), ImVec2(0, 1), ImVec2(1, 0));
}

void DrawShaderTab(EditorApp& app) {
    auto& s = S();
    if (!s.inited) { s.inited = true; s.text = ShaderTemplates().front().body; }
    if (ImGui::BeginCombo("Template", "Load template...")) {
        for (const auto& t : ShaderTemplates())
            if (ImGui::Selectable(t.title)) { s.text = t.body; s.compiled = false; s.diags.clear(); s.log.clear(); }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button("Compile")) CompileShader();
    ImGui::SameLine();
    ImGui::Checkbox("Highlighted view", &s.showHighlight);
    if (!s.status.empty()) { ImGui::SameLine(); ImGui::TextDisabled("%s", s.status.c_str()); }

    float h = ImGui::GetContentRegionAvail().y * 0.45f;
    if (s.showHighlight) {
        ImGui::BeginChild("hl", ImVec2(0, h), true, ImGuiWindowFlags_HorizontalScrollbar);
        DrawHighlighted(s.text);
        ImGui::EndChild();
        ImGui::TextDisabled("Highlighted view is read-only. Untick it to edit.");
    } else {
        if (ImGui::InputTextMultiline("##glsl", &s.text, ImVec2(-1, h), ImGuiInputTextFlags_AllowTabInput)) s.compiled = false;
    }

    for (const auto& d : s.diags)
        ImGui::TextColored(d.error ? ImVec4(1, .4f, .4f, 1) : ImVec4(1, .8f, .3f, 1), "%s line %d: %s",
                           d.error ? "Error" : "Warning", d.line + 1, d.message.c_str());
    if (!s.log.empty() && ImGui::TreeNode("Raw driver log")) { ImGui::TextWrapped("%s", s.log.c_str()); ImGui::TreePop(); }

    ImGui::Separator();
    for (auto& u : ExtractUniforms(s.text)) {
        if (u.name == "uTime" || u.name == "uResolution") continue;
        float& v = s.values.emplace(u.name, u.lo).first->second;
        if (u.type == "float" || u.type == "int") ImGui::SliderFloat(u.name.c_str(), &v, u.lo, u.hi);
    }
    DrawShaderPreview(ImGui::GetContentRegionAvail().x > 256 ? 256.0f : ImGui::GetContentRegionAvail().x);

    ImGui::Separator();
    ImGui::InputText("Shader file", &s.path);
    std::string full = app.project.Valid() ? (app.project.root / s.path).string() : s.path;
    if (ImGui::Button("Save##sh")) s.status = fs::WriteText(full, s.text) ? "Saved " + full : "Save failed";
    ImGui::SameLine();
    if (ImGui::Button("Load##sh")) {
        std::string t = fs::Exists(full) ? fs::ReadText(full) : std::string();
        if (!t.empty()) { s.text = t; s.compiled = false; s.status = "Loaded " + full; } else s.status = "Load failed";
    }
    ImGui::TextDisabled("Visual node editing is not implemented.");
}

} // namespace

void EditorApp::DrawMaterialEditor() {
    if (!showMaterialEditor) return;
    ImGui::SetNextWindowSize(ImVec2(620, 760), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Material & Shader Editor", &showMaterialEditor)) { ImGui::End(); return; }
    if (ImGui::BeginTabBar("matshader")) {
        if (ImGui::BeginTabItem("Material")) { DrawMaterialTab(*this); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Shader")) { DrawShaderTab(*this); ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

} // namespace strata
