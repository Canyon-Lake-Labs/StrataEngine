// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Renderer/Mesh.h"
#include <string>
#include <vector>

namespace strata {

// Wavefront OBJ: v/vt/vn, faces with 3+ vertices (fan-triangulated), negative
// indices, and missing normals (computed flat-smooth). Materials are ignored.
bool ParseObj(const std::string& text, std::vector<Vertex>& vertices, std::vector<uint32_t>& indices,
              std::string* error = nullptr);
bool LoadObjFile(const std::string& path, std::vector<Vertex>& vertices, std::vector<uint32_t>& indices,
                 std::string* error = nullptr);

} // namespace strata
