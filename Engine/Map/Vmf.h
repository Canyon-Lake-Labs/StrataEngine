// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>

namespace strata {

class Scene;

// Imports the practical subset of Valve Map Format data: world/entity solids
// (axis-aligned brush bounds), point entities, lights, player starts and props.
// It does not claim to load BSP compile data, displacements, overlays or VMTs.
bool ImportVmfText(const std::string& text, Scene& scene, std::string* error = nullptr);
bool ImportVmfFile(const std::string& path, Scene& scene, std::string* error = nullptr);

} // namespace strata
