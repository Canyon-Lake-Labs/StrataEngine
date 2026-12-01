// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Renderer/Mesh.h"
#include <cstdint>
#include <string>
#include <vector>

namespace strata {

// glTF 2.0 (.gltf with embedded/external buffers, and binary .glb). All mesh
// primitives (triangle lists/strips/fans) in the default scene are merged into
// one static mesh with node transforms baked in. Materials, skins and
// animations are ignored.
bool ParseGltf(const std::string& jsonText, const std::vector<uint8_t>* glbBin, const std::string& baseDir,
               std::vector<Vertex>& vertices, std::vector<uint32_t>& indices, std::string* error = nullptr);
bool ParseGlb(const std::vector<uint8_t>& data, std::vector<Vertex>& vertices, std::vector<uint32_t>& indices,
              std::string* error = nullptr);
bool LoadGltfFile(const std::string& path, std::vector<Vertex>& vertices, std::vector<uint32_t>& indices,
                  std::string* error = nullptr);

std::vector<uint8_t> Base64Decode(const std::string& in);

} // namespace strata
