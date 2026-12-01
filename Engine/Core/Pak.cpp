// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/Pak.h"
#include <cstring>
#include <fstream>

namespace strata {

namespace {
constexpr char kMagic[8] = {'S', 'T', 'R', 'P', 'A', 'K', '0', '1'};
void PutU64(std::string& s, uint64_t v) { for (int i = 0; i < 8; ++i) s.push_back((char)((v >> (8 * i)) & 0xFF)); }
void PutU32(std::string& s, uint32_t v) { for (int i = 0; i < 4; ++i) s.push_back((char)((v >> (8 * i)) & 0xFF)); }
uint64_t GetU64(const unsigned char* p) { uint64_t v = 0; for (int i = 0; i < 8; ++i) v |= (uint64_t)p[i] << (8 * i); return v; }
uint32_t GetU32(const unsigned char* p) { uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8 * i); return v; }
}

void PakWriter::Add(const std::string& name, const void* data, size_t size) {
    auto& v = m_files[fs::NormalizeSlashes(name)];
    v.assign((const uint8_t*)data, (const uint8_t*)data + size);
}

bool PakWriter::Write(const fs::Path& file, std::string* error) const {
    // Layout: magic, u32 count, per entry {u32 nameLen, name, u64 offset, u64 size}, then data.
    std::string index;
    uint64_t headerSize = 8 + 4;
    for (auto& [name, _] : m_files) headerSize += 4 + name.size() + 16;
    uint64_t offset = headerSize;
    PutU32(index, (uint32_t)m_files.size());
    for (auto& [name, data] : m_files) {
        PutU32(index, (uint32_t)name.size());
        index += name;
        PutU64(index, offset);
        PutU64(index, data.size());
        offset += data.size();
    }
    fs::CreateDirectories(file.parent_path());
    std::ofstream f(file, std::ios::binary | std::ios::trunc);
    if (!f) { if (error) *error = "cannot write " + file.string(); return false; }
    f.write(kMagic, 8);
    f.write(index.data(), (std::streamsize)index.size());
    for (auto& [name, data] : m_files) f.write((const char*)data.data(), (std::streamsize)data.size());
    if (!f.good()) { if (error) *error = "write failed: " + file.string(); return false; }
    return true;
}

std::shared_ptr<Pak> Pak::Open(const fs::Path& file, std::string* error) {
    std::ifstream f(file, std::ios::binary | std::ios::ate);
    auto fail = [&](const std::string& m) { if (error) *error = m + ": " + file.string(); return std::shared_ptr<Pak>(); };
    if (!f) return fail("cannot open pak");
    uint64_t total = (uint64_t)f.tellg();
    f.seekg(0);
    char magic[8];
    unsigned char b4[4], b8[8];
    if (!f.read(magic, 8) || std::memcmp(magic, kMagic, 8) != 0) return fail("not a Strata pak");
    if (!f.read((char*)b4, 4)) return fail("truncated pak");
    uint32_t count = GetU32(b4);
    auto pak = std::make_shared<Pak>();
    pak->m_file = file;
    for (uint32_t i = 0; i < count; ++i) {
        if (!f.read((char*)b4, 4)) return fail("truncated pak index");
        uint32_t n = GetU32(b4);
        if (n > 4096) return fail("corrupt pak index");
        std::string name(n, '\0');
        if (!f.read(name.data(), n) || !f.read((char*)b8, 8)) return fail("truncated pak index");
        Entry e;
        e.offset = GetU64(b8);
        if (!f.read((char*)b8, 8)) return fail("truncated pak index");
        e.size = GetU64(b8);
        if (e.offset > total || e.size > total - e.offset) return fail("corrupt pak entry '" + name + "'");
        pak->m_index[name] = e;
    }
    return pak;
}

bool Pak::Read(const std::string& name, std::vector<uint8_t>& out) const {
    auto it = m_index.find(name);
    if (it == m_index.end()) return false;
    out.assign((size_t)it->second.size, 0);
    if (out.empty()) return true;
    std::ifstream f(m_file, std::ios::binary);
    if (!f) return false;
    f.seekg((std::streamoff)it->second.offset);
    f.read((char*)out.data(), (std::streamsize)out.size());
    return f.good();
}

std::vector<std::string> Pak::Names() const {
    std::vector<std::string> n;
    for (auto& [k, _] : m_index) n.push_back(k);
    return n;
}

} // namespace strata
