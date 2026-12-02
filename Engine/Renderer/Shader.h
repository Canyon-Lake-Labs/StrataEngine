// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include <string>
#include <unordered_map>

namespace strata {

class Shader {
public:
    Shader() = default;
    ~Shader();
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    bool Compile(const std::string& vertexSrc, const std::string& fragmentSrc, const std::string& debugName);
    void Bind() const;
    unsigned int Id() const { return m_program; }
    bool Valid() const { return m_program != 0; }
    // Info log of the last Compile() (empty on success).
    const std::string& Log() const { return m_log; }

    void SetInt(const char* name, int v);
    void SetFloat(const char* name, float v);
    void SetVec2(const char* name, const Vec2& v);
    void SetVec3(const char* name, const Vec3& v);
    void SetVec4(const char* name, const Vec4& v);
    void SetMat4(const char* name, const Mat4& m);

private:
    int Loc(const char* name);
    unsigned int m_program = 0;
    std::string m_log;
    std::unordered_map<std::string, int> m_locs;
};

} // namespace strata
