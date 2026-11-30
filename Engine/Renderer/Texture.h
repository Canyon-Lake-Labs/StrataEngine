// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace strata {

class Texture {
public:
    Texture() = default;
    ~Texture();
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    // Decode with stb_image. Returns false (and leaves texture empty) on failure.
    bool LoadFromFile(const std::string& path);
    bool LoadFromMemory(const uint8_t* rgba, int w, int h);
    // Procedural checker; always succeeds.
    void CreateChecker(int size = 128, int cells = 8, uint32_t a = 0xFFB0B0B0u, uint32_t b = 0xFF606060u);

    void Bind(int unit) const;
    unsigned int Id() const { return m_id; }
    int Width() const { return m_w; }
    int Height() const { return m_h; }
    std::string path;

private:
    unsigned int m_id = 0;
    int m_w = 0, m_h = 0;
};

// Decode helper usable headless (no GL): returns RGBA8 pixels.
bool DecodeImageFile(const std::string& path, std::vector<uint8_t>& rgba, int& w, int& h);

} // namespace strata
