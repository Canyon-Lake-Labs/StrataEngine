// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

namespace strata {

// Color + depth render target. Optionally a depth-only target (shadow map).
class Framebuffer {
public:
    ~Framebuffer();
    void Create(int w, int h, bool depthOnly = false, bool hdr = false, bool sampleDepth = false);
    void Resize(int w, int h);
    void Bind() const;                  // binds and sets viewport
    static void BindDefault(int w, int h);
    void Destroy();

    unsigned int Handle() const { return m_fbo; }
    unsigned int ColorTexture() const { return m_color; }
    unsigned int DepthTexture() const { return m_depthTex; }
    int Width() const { return m_w; }
    int Height() const { return m_h; }
    bool IsHdr() const { return m_hdr; }
    // Color targets created with sampleDepth keep depth+stencil in a texture.
    bool HasDepthTexture() const { return m_depthTex != 0; }

private:
    unsigned int m_fbo = 0, m_color = 0, m_depthRb = 0, m_depthTex = 0;
    int m_w = 0, m_h = 0;
    bool m_depthOnly = false;
    bool m_hdr = false;
    bool m_sampleDepth = false;
};

} // namespace strata
