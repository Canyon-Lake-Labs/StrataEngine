// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Renderer/Texture.h"
#include "Core/Log.h"
#include "Core/DebugTools.h"
#include "Core/FileSystem.h"
#include <glad/gl.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#include "third_party/stb/stb_image.h"

namespace strata {

bool DecodeImageFile(const std::string& path, std::vector<uint8_t>& rgba, int& w, int& h) {
    auto bytes = fs::ReadBinary(path);
    if (bytes.empty()) return false;
    int ch = 0;
    unsigned char* px = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &ch, 4);
    if (!px) return false;
    rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    return true;
}

// RGBA8 plus a full mip chain.
static int64_t GpuBytes(int w, int h) { return (int64_t)w * h * 4 * 4 / 3; }

Texture::~Texture() {
    if (m_id) { Perf().textureBytes -= GpuBytes(m_w, m_h); --Perf().textureCount; }
    if (m_id) glDeleteTextures(1, &m_id);
}

bool Texture::LoadFromMemory(const uint8_t* rgba, int w, int h) {
    if (m_id) { Perf().textureBytes -= GpuBytes(m_w, m_h); --Perf().textureCount; glDeleteTextures(1, &m_id); }
    glGenTextures(1, &m_id);
    glBindTexture(GL_TEXTURE_2D, m_id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    m_w = w; m_h = h;
    Perf().textureBytes += GpuBytes(w, h); ++Perf().textureCount;
    return true;
}

bool Texture::LoadFromFile(const std::string& p) {
    std::vector<uint8_t> px;
    int w = 0, h = 0;
    if (!DecodeImageFile(p, px, w, h)) {
        STRATA_WARN("Texture load failed: {}", p);
        return false;
    }
    path = p;
    return LoadFromMemory(px.data(), w, h);
}

void Texture::CreateChecker(int size, int cells, uint32_t a, uint32_t b) {
    std::vector<uint32_t> px((size_t)size * size);
    int cs = std::max(1, size / cells);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
            px[(size_t)y * size + x] = (((x / cs) + (y / cs)) & 1) ? a : b;
    LoadFromMemory((const uint8_t*)px.data(), size, size);
}

void Texture::Bind(int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, m_id);
}

} // namespace strata
