// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Packed game assets: one .pak file holding every exported asset, mounted under a root
// folder so the normal fs:: reads resolve into it.
#pragma once

#include "Core/FileSystem.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace strata {

class PakWriter {
public:
    // `name` is a forward-slash, root-relative path such as "Assets/Scenes/Main.strscene".
    void Add(const std::string& name, const void* data, size_t size);
    size_t Count() const { return m_files.size(); }
    bool Write(const fs::Path& file, std::string* error = nullptr) const;
private:
    std::map<std::string, std::vector<uint8_t>> m_files;
};

class Pak {
public:
    static std::shared_ptr<Pak> Open(const fs::Path& file, std::string* error = nullptr);
    bool Has(const std::string& name) const { return m_index.count(name) != 0; }
    bool Read(const std::string& name, std::vector<uint8_t>& out) const;
    std::vector<std::string> Names() const;
private:
    struct Entry { uint64_t offset = 0, size = 0; };
    fs::Path m_file;
    std::map<std::string, Entry> m_index;
};

namespace fs {
// While mounted, files below `root` that exist in the pak are served from it (Exists/IsFile/
// ReadText/ReadBinary). A real file on disk is never shadowed: the pak is only the fallback.
void MountPak(const Path& root, std::shared_ptr<Pak> pak);
void UnmountPak();
bool IsPakMounted();
} // namespace fs

} // namespace strata
