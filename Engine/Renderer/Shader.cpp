// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Renderer/Shader.h"
#include "Core/Log.h"
#include <glad/gl.h>
#include <vector>

namespace strata {

#ifdef __EMSCRIPTEN__
// Desktop GLSL 330 core -> WebGL2 GLSL ES 3.00.
static std::string ToGlsl300Es(const std::string& src) {
    const std::string tag = "#version 330 core";
    size_t pos = src.find(tag);
    if (pos == std::string::npos) return src;
    std::string out = src;
    out.replace(pos, tag.size(),
        "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n");
    return out;
}
#endif

static unsigned int CompileStage(unsigned int type, const std::string& srcIn, const std::string& name, std::string* outLog) {
#ifdef __EMSCRIPTEN__
    const std::string src = ToGlsl300Es(srcIn);
#else
    const std::string& src = srcIn;
#endif
    unsigned int s = glCreateShader(type);
    const char* c = src.c_str();
    glShaderSource(s, 1, &c, nullptr);
    glCompileShader(s);
    int ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        int len = 0;
        glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log((size_t)len + 1, 0);
        glGetShaderInfoLog(s, len, nullptr, log.data());
        STRATA_ERROR("Shader '{}' {} stage failed: {}", name, type == GL_VERTEX_SHADER ? "vertex" : "fragment", log.data());
        if (outLog) *outLog += log.data();
        glDeleteShader(s);
        return 0;
    }
    return s;
}

Shader::~Shader() {
    if (m_program) glDeleteProgram(m_program);
}

bool Shader::Compile(const std::string& vs, const std::string& fs, const std::string& name) {
    m_log.clear();
    unsigned int v = CompileStage(GL_VERTEX_SHADER, vs, name, &m_log);
    unsigned int f = CompileStage(GL_FRAGMENT_SHADER, fs, name, &m_log);
    if (!v || !f) {
        if (v) glDeleteShader(v);
        if (f) glDeleteShader(f);
        return false;
    }
    unsigned int p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    int ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        int len = 0;
        glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log((size_t)len + 1, 0);
        glGetProgramInfoLog(p, len, nullptr, log.data());
        STRATA_ERROR("Shader '{}' link failed: {}", name, log.data());
        m_log += log.data();
        glDeleteProgram(p);
        return false;
    }
    if (m_program) glDeleteProgram(m_program);
    m_program = p;
    m_locs.clear();
    return true;
}

void Shader::Bind() const { glUseProgram(m_program); }

int Shader::Loc(const char* name) {
    auto it = m_locs.find(name);
    if (it != m_locs.end()) return it->second;
    int l = glGetUniformLocation(m_program, name);
    m_locs[name] = l;
    return l;
}

void Shader::SetInt(const char* n, int v) { glUniform1i(Loc(n), v); }
void Shader::SetFloat(const char* n, float v) { glUniform1f(Loc(n), v); }
void Shader::SetVec2(const char* n, const Vec2& v) { glUniform2f(Loc(n), v.x, v.y); }
void Shader::SetVec3(const char* n, const Vec3& v) { glUniform3f(Loc(n), v.x, v.y, v.z); }
void Shader::SetVec4(const char* n, const Vec4& v) { glUniform4f(Loc(n), v.x, v.y, v.z, v.w); }
void Shader::SetMat4(const char* n, const Mat4& m) { glUniformMatrix4fv(Loc(n), 1, GL_FALSE, m.Data()); }

} // namespace strata
